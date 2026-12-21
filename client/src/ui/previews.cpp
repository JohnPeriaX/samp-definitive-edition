#include "ui/previews.h"

#include <windows.h>

#include <d3d11.h>
#include <d3dcompiler.h>  // the types only: D3DCompile is looked up at run time
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "log.h"
#include "ui/rwmodel.h"
#include "ui/sprites.h"

namespace sampde::previews {
namespace {

constexpr int kMostPictures = 64;
constexpr int kForgetAfter = 900;    // frames a picture or a model may go unused before it is let go
constexpr int kMostSide = 1024;      // pixels of a picture as shown
constexpr int kFinerUpTo = 512;      // pictures this large or smaller are drawn twice as large, then shrunk
constexpr float kViewWindow = 0.5f;  // samp.dll: RwCameraSetViewWindow(camera, {0.5, 0.5})

template <typename T>
void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

// --- the reading thread: files of the original game ------------------------------------------------------------

std::mutex g_mutex;
std::condition_variable g_wake;
std::deque<int> g_queue;                                // under g_mutex
std::map<int, std::shared_ptr<rwmodel::Model>> g_read;  // under g_mutex; null: it cannot be had

void reader() {
    rwmodel::Library library;
    const std::wstring folder = sprites::original_game();
    const bool open = !folder.empty() && library.open(folder);
    if (!open)
        SLOG("previews: no original GTA San Andreas (samp-de.ini [game] original_game=<its folder>): model previews "
             "show their background only");
    for (;;) {
        int id = 0;
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            g_wake.wait(lock, [] { return !g_queue.empty(); });
            id = g_queue.front();
            g_queue.pop_front();
        }
        auto model = std::make_shared<rwmodel::Model>();
        std::string why = "no original game";
        const bool ok = open && library.load(id, *model, why);
        if (ok)
            SLOG("previews: model %d (%s): %zu vertices, %zu triangles, %zu parts, %zu textures, radius %.2f", id,
                 model->name.c_str(), model->vertices.size(), model->indices.size() / 3, model->parts.size(),
                 model->textures.size(), model->radius);
        else
            SLOG("previews: model %d: %s", id, why.c_str());
        std::lock_guard<std::mutex> lock(g_mutex);
        g_read[id] = ok ? std::move(model) : nullptr;
    }
}

// --- render thread ---------------------------------------------------------------------------------------------

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
int g_frame = 0;
bool g_reading = false;  // the thread runs

struct Pipeline {
    bool tried = false, ok = false;
    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11InputLayout* layout = nullptr;
    ID3D11Buffer* constants = nullptr;
    ID3D11SamplerState* sampler = nullptr;
    ID3D11RasterizerState* raster = nullptr;
    ID3D11BlendState* opaque = nullptr;
    ID3D11BlendState* blend = nullptr;
    ID3D11DepthStencilState* depth = nullptr;
    ID3D11ShaderResourceView* white = nullptr;
    UINT samples = 1;
} g_p;

struct Constants {
    float mvp[16];
    float tint[4];
    float cut[4];  // x: what has less alpha is not drawn
};

const char kShader[] = R"(
cbuffer Constants : register(b0) {
    row_major float4x4 mvp;
    float4 tint;
    float4 cut;
};
struct In { float3 pos : POSITION; float2 uv : TEXCOORD0; float4 colour : COLOR0; };
struct Out { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 colour : COLOR0; };
Out vs(In i) {
    Out o;
    o.pos = mul(float4(i.pos, 1), mvp);
    o.uv = i.uv;
    o.colour = i.colour * tint;
    return o;
}
Texture2D picture : register(t0);
SamplerState smooth : register(s0);
float4 ps(Out i) : SV_Target {
    float4 c = picture.Sample(smooth, i.uv) * i.colour;
    clip(c.a - cut.x);
    return c;
}
)";

ID3DBlob* compile(pD3DCompile fn, const char* entry, const char* target) {
    ID3DBlob* code = nullptr;
    ID3DBlob* errors = nullptr;
    const HRESULT hr = fn(kShader, sizeof(kShader) - 1, "previews", nullptr, nullptr, entry, target,
                          D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (FAILED(hr)) {
        SLOG("previews: shader %s: %s", entry, errors ? static_cast<const char*>(errors->GetBufferPointer()) : "failed");
        release(code);
    }
    release(errors);
    return code;
}

bool make_pipeline() {
    if (g_p.tried) return g_p.ok;
    g_p.tried = true;
    const HMODULE dll = LoadLibraryW(L"d3dcompiler_47.dll");
    const auto fn = dll ? reinterpret_cast<pD3DCompile>(GetProcAddress(dll, "D3DCompile")) : nullptr;
    if (!fn) {
        SLOG("previews: no d3dcompiler_47.dll: model previews show their background only");
        return false;
    }
    ID3DBlob* vs = compile(fn, "vs", "vs_4_0");
    ID3DBlob* ps = compile(fn, "ps", "ps_4_0");
    bool ok = vs && ps;
    ok = ok && SUCCEEDED(g_device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &g_p.vs));
    ok = ok && SUCCEEDED(g_device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &g_p.ps));
    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    static_assert(sizeof(rwmodel::Vertex) == 24, "the layout above");
    ok = ok && SUCCEEDED(g_device->CreateInputLayout(layout, 3, vs->GetBufferPointer(), vs->GetBufferSize(), &g_p.layout));
    release(vs);
    release(ps);

    D3D11_BUFFER_DESC cb = {};
    cb.ByteWidth = sizeof(Constants);
    cb.Usage = D3D11_USAGE_DEFAULT;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ok = ok && SUCCEEDED(g_device->CreateBuffer(&cb, nullptr, &g_p.constants));

    D3D11_SAMPLER_DESC sd = {};
    sd.Filter = D3D11_FILTER_ANISOTROPIC;
    sd.MaxAnisotropy = 8;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    ok = ok && SUCCEEDED(g_device->CreateSamplerState(&sd, &g_p.sampler));

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;  // RenderWare's models count on both sides now and then
    rd.DepthClipEnable = TRUE;
    rd.MultisampleEnable = TRUE;
    ok = ok && SUCCEEDED(g_device->CreateRasterizerState(&rd, &g_p.raster));

    D3D11_BLEND_DESC bd = {};
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ok = ok && SUCCEEDED(g_device->CreateBlendState(&bd, &g_p.opaque));
    bd.RenderTarget[0].BlendEnable = TRUE;
    bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    // The alpha the way samp.dll's raster gets it: Direct3D 9 blends it by the same factors as the colour, so a
    // see-through part over the clear background leaves its alpha squared. The enter marker's faint rim (alpha 34)
    // nearly vanishes there; added up as straight alpha it was a dim square around the picture.
    bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_SRC_ALPHA;
    bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    ok = ok && SUCCEEDED(g_device->CreateBlendState(&bd, &g_p.blend));

    D3D11_DEPTH_STENCIL_DESC dd = {};
    dd.DepthEnable = TRUE;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    ok = ok && SUCCEEDED(g_device->CreateDepthStencilState(&dd, &g_p.depth));

    const uint32_t white = 0xFFFFFFFF;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = td.Height = td.MipLevels = td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    const D3D11_SUBRESOURCE_DATA init = {&white, 4, 0};
    ID3D11Texture2D* tex = nullptr;
    ok = ok && SUCCEEDED(g_device->CreateTexture2D(&td, &init, &tex)) &&
         SUCCEEDED(g_device->CreateShaderResourceView(tex, nullptr, &g_p.white));
    release(tex);

    UINT colour_quality = 0, depth_quality = 0;
    if (SUCCEEDED(g_device->CheckMultisampleQualityLevels(DXGI_FORMAT_R8G8B8A8_UNORM, 4, &colour_quality)) &&
        SUCCEEDED(g_device->CheckMultisampleQualityLevels(DXGI_FORMAT_D24_UNORM_S8_UINT, 4, &depth_quality)) &&
        colour_quality > 0 && depth_quality > 0)
        g_p.samples = 4;
    g_p.ok = ok;
    SLOG("previews: %s (%u samples)", ok ? "ready" : "could not make the pipeline", g_p.samples);
    return ok;
}

ID3D11ShaderResourceView* make_texture(const txd::Image& image) {
    if (image.width <= 0 || image.height <= 0 || image.data.empty()) return nullptr;
    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = static_cast<UINT>(image.width);
    desc.Height = static_cast<UINT>(image.height);
    desc.ArraySize = 1;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    UINT block = 0;
    switch (image.format) {
    case txd::Format::BC1: desc.Format = DXGI_FORMAT_BC1_UNORM, block = 8; break;
    case txd::Format::BC2: desc.Format = DXGI_FORMAT_BC2_UNORM, block = 16; break;
    case txd::Format::BC3: desc.Format = DXGI_FORMAT_BC3_UNORM, block = 16; break;
    case txd::Format::BGRA8: desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM; break;
    }
    ID3D11Texture2D* tex = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    if (block) {
        if (image.width % 4 || image.height % 4) return nullptr;
        std::vector<D3D11_SUBRESOURCE_DATA> levels;
        levels.push_back({image.data.data(), image.pitch, 0});
        for (size_t i = 0; i < image.levels.size(); ++i) {
            const UINT w = std::max(1u, desc.Width >> (i + 1));
            levels.push_back({image.levels[i].data(), std::max(1u, (w + 3) / 4) * block, 0});
        }
        desc.MipLevels = static_cast<UINT>(levels.size());
        if (FAILED(g_device->CreateTexture2D(&desc, levels.data(), &tex))) return nullptr;
        g_device->CreateShaderResourceView(tex, nullptr, &view);
    } else {
        desc.MipLevels = 0;
        desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
        desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        if (FAILED(g_device->CreateTexture2D(&desc, nullptr, &tex))) return nullptr;
        g_context->UpdateSubresource(tex, 0, nullptr, image.data.data(), image.pitch, 0);
        if (SUCCEEDED(g_device->CreateShaderResourceView(tex, nullptr, &view))) g_context->GenerateMips(view);
    }
    release(tex);
    return view;
}

struct GpuModel {
    std::vector<rwmodel::Part> parts;
    bool vehicle = false;
    int colour1 = 1, colour2 = 1;
    float centre[3] = {}, radius = 1;
    ID3D11Buffer* vertices = nullptr;
    ID3D11Buffer* indices = nullptr;
    std::vector<ID3D11ShaderResourceView*> textures;
    int used = 0;
    ~GpuModel() {
        release(vertices);
        release(indices);
        for (auto*& t : textures) release(t);
    }
};

std::map<int, std::unique_ptr<GpuModel>> g_models;
std::set<int> g_asked, g_missing;

std::unique_ptr<GpuModel> upload(const rwmodel::Model& m) {
    auto g = std::make_unique<GpuModel>();
    g->parts = m.parts;
    g->vehicle = m.vehicle;
    g->colour1 = m.colour1;
    g->colour2 = m.colour2;
    std::memcpy(g->centre, m.centre, sizeof(g->centre));
    g->radius = std::max(m.radius, 0.01f);
    D3D11_BUFFER_DESC bd = {};
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.ByteWidth = static_cast<UINT>(m.vertices.size() * sizeof(rwmodel::Vertex));
    D3D11_SUBRESOURCE_DATA init = {m.vertices.data(), 0, 0};
    if (FAILED(g_device->CreateBuffer(&bd, &init, &g->vertices))) return nullptr;
    bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    bd.ByteWidth = static_cast<UINT>(m.indices.size() * sizeof(uint32_t));
    init.pSysMem = m.indices.data();
    if (FAILED(g_device->CreateBuffer(&bd, &init, &g->indices))) return nullptr;
    for (const txd::Image& image : m.textures) g->textures.push_back(make_texture(image));
    return g;
}

// The model, once read and on the GPU; asks the reading thread for it the first time.
GpuModel* model_for(int id) {
    const auto it = g_models.find(id);
    if (it != g_models.end()) return it->second.get();
    if (g_missing.count(id)) return nullptr;
    std::shared_ptr<rwmodel::Model> read;
    bool known = false;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        const auto r = g_read.find(id);
        if (r != g_read.end()) {
            known = true;
            read = r->second;
            g_read.erase(r);
        }
    }
    if (!known) {
        if (g_asked.insert(id).second) {
            if (!g_reading) {
                g_reading = true;
                std::thread(reader).detach();
            }
            std::lock_guard<std::mutex> lock(g_mutex);
            g_queue.push_back(id);
            g_wake.notify_one();
        }
        return nullptr;
    }
    std::unique_ptr<GpuModel> g = read ? upload(*read) : nullptr;
    if (!g) {
        g_missing.insert(id);
        return nullptr;
    }
    return g_models.emplace(id, std::move(g)).first->second.get();
}

struct Key {
    int model;
    float rx, ry, rz, zoom;
    int colour1, colour2;
    uint32_t back;
    int width, height;
    auto tie() const { return std::tie(model, rx, ry, rz, zoom, colour1, colour2, back, width, height); }
    bool operator<(const Key& o) const { return tie() < o.tie(); }
};

struct Picture {
    ID3D11Texture2D* target_texture = nullptr;  // multisampled, or the shown one itself
    ID3D11RenderTargetView* target = nullptr;
    ID3D11Texture2D* depth_texture = nullptr;
    ID3D11DepthStencilView* depth = nullptr;
    ID3D11Texture2D* shown_texture = nullptr;
    ID3D11ShaderResourceView* shown = nullptr;
    int width = 0, height = 0;  // drawn at, maybe twice the size shown
    bool drawn = false;
    int used = 0;
    ~Picture() {
        release(target);
        release(target_texture);
        release(depth);
        release(depth_texture);
        release(shown);
        release(shown_texture);
    }
};

std::map<Key, std::unique_ptr<Picture>> g_pictures;

// Small pictures are drawn twice as large and shrunk by their mip levels: finer edges and cut-outs than the
// multisampling alone gives.
std::unique_ptr<Picture> make_picture(int w, int h) {
    auto p = std::make_unique<Picture>();
    const int scale = std::max(w, h) <= kFinerUpTo ? 2 : 1;
    p->width = w * scale;
    p->height = h * scale;
    D3D11_TEXTURE2D_DESC td = {};
    td.Width = static_cast<UINT>(p->width);
    td.Height = static_cast<UINT>(p->height);
    td.MipLevels = 0;  // all: ImGui samples the one as large as it is shown
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    if (FAILED(g_device->CreateTexture2D(&td, nullptr, &p->shown_texture)) ||
        FAILED(g_device->CreateShaderResourceView(p->shown_texture, nullptr, &p->shown)))
        return nullptr;
    td.MipLevels = 1;
    td.MiscFlags = 0;
    if (g_p.samples > 1) {
        td.SampleDesc.Count = g_p.samples;
        td.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(g_device->CreateTexture2D(&td, nullptr, &p->target_texture))) return nullptr;
    } else {
        p->target_texture = p->shown_texture;
        p->target_texture->AddRef();
    }
    if (FAILED(g_device->CreateRenderTargetView(p->target_texture, nullptr, &p->target))) return nullptr;
    td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    td.SampleDesc.Count = g_p.samples;
    if (FAILED(g_device->CreateTexture2D(&td, nullptr, &p->depth_texture)) ||
        FAILED(g_device->CreateDepthStencilView(p->depth_texture, nullptr, &p->depth)))
        return nullptr;
    return p;
}

// Row vectors: v' = v * m.
void multiply(const float a[16], const float b[16], float out[16]) {
    float r[16];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            r[i * 4 + j] = 0;
            for (int k = 0; k < 4; ++k) r[i * 4 + j] += a[i * 4 + k] * b[k * 4 + j];
        }
    std::memcpy(out, r, sizeof(r));
}

// The model's sphere in the middle, turned about x, then y, then z (degrees), seen from its front (+Y) at the
// distance where the sphere touches the edges of the view window, times the zoom.
void transform(const Key& k, const GpuModel& g, float out[16]) {
    const float pi = 3.14159265f;
    const float a = k.rx * pi / 180, b = k.ry * pi / 180, c = k.rz * pi / 180;
    const float ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b), cc = std::cos(c), sc = std::sin(c);
    // R = Rx * Ry * Rz for column vectors: the model turns about Z first, then Y, then X, as RwFrameRotate with
    // rwCOMBINEPRECONCAT builds it. So rx 258 shows a server's cone (19198, rot 258 0 228) end on: the round shade
    // under its radar.
    const float rx[9] = {1, 0, 0, 0, ca, -sa, 0, sa, ca};
    const float ry[9] = {cb, 0, sb, 0, 1, 0, -sb, 0, cb};
    const float rz[9] = {cc, -sc, 0, sc, cc, 0, 0, 0, 1};
    float xy[9] = {}, r[9] = {};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int n = 0; n < 3; ++n) xy[i * 3 + j] += rx[i * 3 + n] * ry[n * 3 + j];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int n = 0; n < 3; ++n) r[i * 3 + j] += xy[i * 3 + n] * rz[n * 3 + j];
    const float d = g.radius / std::sin(std::atan(kViewWindow)) * std::max(k.zoom, 0.05f);
    const float n = std::max(0.01f, std::max(d - g.radius * 1.5f, d * 0.01f)), f = d + g.radius * 1.5f + 1.0f;
    const float centre[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -g.centre[0], -g.centre[1], -g.centre[2], 1};
    const float turn[16] = {r[0], r[3], r[6], 0, r[1], r[4], r[7], 0, r[2], r[5], r[8], 0, 0, 0, 0, 1};  // R transposed
    // The camera looks along -Y, up is +Z, its right is -X: x' = -x, y' = z, depth = d - y.
    const float view[16] = {-1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, 0, 0, d, 1};
    const float s = 1 / kViewWindow;
    const float project[16] = {s, 0, 0, 0, 0, s, 0, 0, 0, 0, f / (f - n), 1, 0, 0, -n * f / (f - n), 0};
    float m[16];
    multiply(centre, turn, m);
    multiply(m, view, m);
    multiply(m, project, out);
}

void rgba(uint32_t c, float out[4]) {
    for (int i = 0; i < 4; ++i) out[i] = static_cast<float>(c >> (8 * i) & 0xFF) / 255.0f;
}

void paint(Picture& p, const Key& k, const GpuModel& g) {
    float clear[4];
    rgba(k.back, clear);
    g_context->ClearRenderTargetView(p.target, clear);
    g_context->ClearDepthStencilView(p.depth, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    g_context->OMSetRenderTargets(1, &p.target, p.depth);
    const D3D11_VIEWPORT vp = {0, 0, static_cast<float>(p.width), static_cast<float>(p.height), 0, 1};
    g_context->RSSetViewports(1, &vp);
    Constants c = {};
    transform(k, g, c.mvp);
    const int paints[5] = {0, k.colour1 >= 0 ? k.colour1 : g.colour1, k.colour2 >= 0 ? k.colour2 : g.colour2,
                           k.colour1 >= 0 ? k.colour1 : g.colour1, k.colour2 >= 0 ? k.colour2 : g.colour2};
    for (int pass = 0; pass < 2; ++pass) {
        g_context->OMSetBlendState(pass ? g_p.blend : g_p.opaque, nullptr, 0xFFFFFFFF);
        for (const rwmodel::Part& part : g.parts) {
            if (part.translucent != (pass == 1)) continue;
            const uint32_t colour =
                part.paint ? (rwmodel::vehicle_colour(paints[part.paint]) & 0x00FFFFFF) | (part.colour & 0xFF000000) : part.colour;
            rgba(colour, c.tint);
            c.cut[0] = pass ? 1.0f / 255.0f : 0.5f;
            g_context->UpdateSubresource(g_p.constants, 0, nullptr, &c, 0, 0);
            ID3D11ShaderResourceView* tex = part.texture >= 0 && part.texture < static_cast<int>(g.textures.size()) &&
                                                    g.textures[static_cast<size_t>(part.texture)]
                                                ? g.textures[static_cast<size_t>(part.texture)]
                                                : g_p.white;
            g_context->PSSetShaderResources(0, 1, &tex);
            g_context->DrawIndexed(part.count, part.first, 0);
        }
    }
    if (g_p.samples > 1) g_context->ResolveSubresource(p.shown_texture, 0, p.target_texture, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    g_context->OMSetRenderTargets(0, nullptr, nullptr);  // not a target while its levels are made
    g_context->GenerateMips(p.shown);
    p.drawn = true;
}

// The device's state, as Dear ImGui's DX11 backend keeps it, and the targets and the other shader stages.
struct Saved {
    UINT scissors_count = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE, viewports_count = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    D3D11_RECT scissors[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    D3D11_VIEWPORT viewports[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
    ID3D11RasterizerState* raster = nullptr;
    ID3D11BlendState* blend = nullptr;
    FLOAT blend_factor[4] = {};
    UINT sample_mask = 0;
    UINT stencil_ref = 0;
    ID3D11DepthStencilState* depth = nullptr;
    ID3D11ShaderResourceView* ps_view = nullptr;
    ID3D11SamplerState* ps_sampler = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11VertexShader* vs = nullptr;
    ID3D11GeometryShader* gs = nullptr;
    ID3D11HullShader* hs = nullptr;
    ID3D11DomainShader* ds = nullptr;
    ID3D11ClassInstance* ps_instances[256] = {};
    ID3D11ClassInstance* vs_instances[256] = {};
    ID3D11ClassInstance* gs_instances[256] = {};
    ID3D11ClassInstance* hs_instances[256] = {};
    ID3D11ClassInstance* ds_instances[256] = {};
    UINT ps_count = 256, vs_count = 256, gs_count = 256, hs_count = 256, ds_count = 256;
    ID3D11Buffer* vs_constants = nullptr;
    ID3D11Buffer* ps_constants = nullptr;
    D3D11_PRIMITIVE_TOPOLOGY topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
    ID3D11Buffer* index_buffer = nullptr;
    ID3D11Buffer* vertex_buffer = nullptr;
    UINT index_offset = 0, vertex_stride = 0, vertex_offset = 0;
    DXGI_FORMAT index_format = DXGI_FORMAT_UNKNOWN;
    ID3D11InputLayout* layout = nullptr;
    ID3D11RenderTargetView* targets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
    ID3D11DepthStencilView* depth_view = nullptr;

    void take(ID3D11DeviceContext* c) {
        c->RSGetScissorRects(&scissors_count, scissors);
        c->RSGetViewports(&viewports_count, viewports);
        c->RSGetState(&raster);
        c->OMGetBlendState(&blend, blend_factor, &sample_mask);
        c->OMGetDepthStencilState(&depth, &stencil_ref);
        c->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, targets, &depth_view);
        c->PSGetShaderResources(0, 1, &ps_view);
        c->PSGetSamplers(0, 1, &ps_sampler);
        c->PSGetShader(&ps, ps_instances, &ps_count);
        c->VSGetShader(&vs, vs_instances, &vs_count);
        c->GSGetShader(&gs, gs_instances, &gs_count);
        c->HSGetShader(&hs, hs_instances, &hs_count);
        c->DSGetShader(&ds, ds_instances, &ds_count);
        c->VSGetConstantBuffers(0, 1, &vs_constants);
        c->PSGetConstantBuffers(0, 1, &ps_constants);
        c->IAGetPrimitiveTopology(&topology);
        c->IAGetIndexBuffer(&index_buffer, &index_format, &index_offset);
        c->IAGetVertexBuffers(0, 1, &vertex_buffer, &vertex_stride, &vertex_offset);
        c->IAGetInputLayout(&layout);
    }

    void put_back(ID3D11DeviceContext* c) {
        c->RSSetScissorRects(scissors_count, scissors);
        c->RSSetViewports(viewports_count, viewports);
        c->RSSetState(raster);
        c->OMSetBlendState(blend, blend_factor, sample_mask);
        c->OMSetDepthStencilState(depth, stencil_ref);
        c->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, targets, depth_view);
        c->PSSetShaderResources(0, 1, &ps_view);
        c->PSSetSamplers(0, 1, &ps_sampler);
        c->PSSetShader(ps, ps_instances, ps_count);
        c->VSSetShader(vs, vs_instances, vs_count);
        c->GSSetShader(gs, gs_instances, gs_count);
        c->HSSetShader(hs, hs_instances, hs_count);
        c->DSSetShader(ds, ds_instances, ds_count);
        c->VSSetConstantBuffers(0, 1, &vs_constants);
        c->PSSetConstantBuffers(0, 1, &ps_constants);
        c->IASetPrimitiveTopology(topology);
        c->IASetIndexBuffer(index_buffer, index_format, index_offset);
        c->IASetVertexBuffers(0, 1, &vertex_buffer, &vertex_stride, &vertex_offset);
        c->IASetInputLayout(layout);
        release(raster);
        release(blend);
        release(depth);
        for (auto*& t : targets) release(t);
        release(depth_view);
        release(ps_view);
        release(ps_sampler);
        release(ps);
        release(vs);
        release(gs);
        release(hs);
        release(ds);
        for (UINT i = 0; i < ps_count; ++i) release(ps_instances[i]);
        for (UINT i = 0; i < vs_count; ++i) release(vs_instances[i]);
        for (UINT i = 0; i < gs_count; ++i) release(gs_instances[i]);
        for (UINT i = 0; i < hs_count; ++i) release(hs_instances[i]);
        for (UINT i = 0; i < ds_count; ++i) release(ds_instances[i]);
        release(vs_constants);
        release(ps_constants);
        release(index_buffer);
        release(vertex_buffer);
        release(layout);
    }
};

void forget_old() {
    for (auto it = g_pictures.begin(); it != g_pictures.end();) {
        if (g_frame - it->second->used > kForgetAfter) it = g_pictures.erase(it);
        else ++it;
    }
    for (auto it = g_models.begin(); it != g_models.end();) {
        if (g_frame - it->second->used > kForgetAfter) {
            g_asked.erase(it->first);  // read again when it is wanted again
            it = g_models.erase(it);
        } else {
            ++it;
        }
    }
}

}  // namespace

bool draw(ImDrawList* dl, const Look& look, const ImVec2& a, const ImVec2& b, const ImVec2& uv0, const ImVec2& uv1,
          uint32_t colour) {
    if (!g_device || (g_p.tried && !g_p.ok) || look.model <= 0) return false;
    GpuModel* g = model_for(look.model);
    if (!g) return false;
    const auto side = [](float pixels) { return std::clamp(static_cast<int>(std::ceil(std::fabs(pixels) / 8)) * 8, 16, kMostSide); };
    Key k{look.model, look.rot[0], look.rot[1], look.rot[2], look.zoom, look.colour1, look.colour2, look.back,
          side(b.x - a.x), side(b.y - a.y)};
    if (!g->vehicle) k.colour1 = k.colour2 = -1;
    auto it = g_pictures.find(k);
    if (it == g_pictures.end()) {
        if (static_cast<int>(g_pictures.size()) >= kMostPictures) {
            auto oldest = std::min_element(g_pictures.begin(), g_pictures.end(),
                                           [](const auto& x, const auto& y) { return x.second->used < y.second->used; });
            if (oldest->second->used == g_frame) return false;  // in this frame's draw list already
            g_pictures.erase(oldest);
        }
        if (!make_pipeline()) return false;
        std::unique_ptr<Picture> p = make_picture(k.width, k.height);
        if (!p) return false;
        it = g_pictures.emplace(k, std::move(p)).first;
    }
    it->second->used = g_frame;
    g->used = g_frame;
    dl->AddImage(reinterpret_cast<ImTextureID>(it->second->shown), a, b, uv0, uv1, colour);
    return true;
}

void render(ID3D11Device* device, ID3D11DeviceContext* context) {
    g_device = device;
    g_context = context;
    ++g_frame;
    bool any = false;
    for (const auto& [k, p] : g_pictures) any |= !p->drawn;
    if (any && g_p.ok) {
        Saved saved;
        saved.take(context);
        context->RSSetState(g_p.raster);
        context->OMSetDepthStencilState(g_p.depth, 0);
        context->IASetInputLayout(g_p.layout);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->VSSetShader(g_p.vs, nullptr, 0);
        context->PSSetShader(g_p.ps, nullptr, 0);
        context->GSSetShader(nullptr, nullptr, 0);
        context->HSSetShader(nullptr, nullptr, 0);
        context->DSSetShader(nullptr, nullptr, 0);
        context->VSSetConstantBuffers(0, 1, &g_p.constants);
        context->PSSetConstantBuffers(0, 1, &g_p.constants);
        context->PSSetSamplers(0, 1, &g_p.sampler);
        for (const auto& [k, p] : g_pictures) {
            if (p->drawn) continue;
            const auto m = g_models.find(k.model);
            if (m == g_models.end()) continue;
            const UINT stride = sizeof(rwmodel::Vertex), offset = 0;
            context->IASetVertexBuffers(0, 1, &m->second->vertices, &stride, &offset);
            context->IASetIndexBuffer(m->second->indices, DXGI_FORMAT_R32_UINT, 0);
            paint(*p, k, *m->second);
        }
        saved.put_back(context);
    }
    if (g_frame % 60 == 0) forget_old();
}

}  // namespace sampde::previews
