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

#include "game/matrules.h"
#include "game/pakindex.h"
#include "game/runmesh.h"
#include "gamepak.h"
#include "log.h"
#include "ui/rwmodel.h"
#include "ui/sprites.h"
#include "ui/umodel.h"

namespace sampde::previews {
namespace {

constexpr int kMostPictures = 256;
constexpr int kForgetAfter = 900;    // frames a picture or a model may go unused before it is let go
constexpr int kMostSide = 1024;      // pixels of a picture as shown
constexpr int kFinerUpTo = 512;      // pictures this large or smaller are drawn twice as large, then shrunk
constexpr float kViewWindow = 0.5f;  // samp.dll: RwCameraSetViewWindow(camera, {0.5, 0.5})
constexpr int kPlainTextures = 512, kFineTextures = 2048;  // pixels of a texture at most
constexpr int kFineFrom = 400;                             // pictures this large or larger take the fine ones
constexpr int kReaders = 2;                                // threads that read models
constexpr int kUploads = 2;                                // models that go to the GPU in one frame at most

template <typename T>
void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

// --- the reading threads: this game's files, and those of the original one ----------------------------------------

using Which = std::pair<int, bool>;  // the model, and whether with its fine textures

std::mutex g_mutex;
std::condition_variable g_wake;
std::deque<Which> g_queue;                                 // under g_mutex
std::map<Which, std::shared_ptr<umodel::Model>> g_read;    // under g_mutex; null: it cannot be had
std::wstring g_pak, g_oodle;                               // before the threads start

struct Sources {
    gamepak::Pak pak{g_pak, g_oodle};
    gamepak::Pak added{g_pak.substr(0, g_pak.find_last_of(L"\\/") + 1) + L"~mods\\zzz_sampde_textures_P.pak", g_oodle};  // ours, where it is
    bool with_added = false;
    umodel::Library ours{[this](const std::string& name, uint64_t from, uint64_t size, std::vector<uint8_t>& out) {
        return pak.read(name, from, size, out).empty() || (with_added && added.read(name, from, size, out).empty());
    }};
    bool open = false;
    std::mutex original_mutex;  // of these two
    rwmodel::Library original;
    bool original_open = false;

    Sources() {
        const ULONGLONG began = GetTickCount64();
        std::string why = g_pak.empty() ? "nobody said where the game's pak is" : pak.open();
        if (why.empty()) why = ours.open();
        open = why.empty();
        with_added = open && added.open().empty();
        original_open = original.open(sprites::original_game(), sprites::samp_files());
        SLOG("previews: %s, %llu ms; %s", open ? "this game's models are open" : ("this game's models are not to be had: " + why).c_str(),
             GetTickCount64() - began,
             original_open ? "SA-MP's own come from its files" : "SA-MP's files are nowhere (samp-de.ini [game] original_game=<the original game's folder>): none of its own");
    }
};

void picture(txd::Image&& image, umodel::Model& to) {
    auto t = std::make_shared<umodel::Texture>();
    t->image = std::move(image);
    to.textures.push_back(std::move(t));
}

// A model of the original's as SA-MP shows it, where this game's own cannot be read: without light and shade.
void take(rwmodel::Model&& from, umodel::Model& to) {
    to = umodel::Model{};
    to.id = from.id;
    to.name = std::move(from.name);
    to.ped = from.id <= 311;
    to.vehicle = from.vehicle;
    to.colour1 = from.colour1;
    to.colour2 = from.colour2;
    to.lit = false;
    for (const rwmodel::Vertex& v : from.vertices) {
        umodel::Vertex o = {};
        std::memcpy(o.pos, v.pos, sizeof(o.pos));
        std::memcpy(o.uv, v.uv, sizeof(o.uv));
        o.colour = v.colour;
        to.vertices.push_back(o);
    }
    to.indices = std::move(from.indices);
    for (const rwmodel::Part& part : from.parts)  // samp.dll's light is white and from everywhere: it outshines them
        for (uint32_t i = part.first; part.lit && i < part.first + part.count; ++i) to.vertices[to.indices[i]].colour |= 0x00FFFFFF;
    for (const rwmodel::Part& part : from.parts) {
        umodel::Part o;
        o.first = part.first;
        o.count = part.count;
        o.base = part.texture;
        for (int i = 0; i < 4; ++i) o.tint[i] = static_cast<float>(part.colour >> (8 * i) & 0xFF) / 255.0f;
        o.paint = part.paint;
        o.blended = part.translucent;
        o.cut = part.translucent ? 1.0f / 255.0f : 0.5f;
        to.parts.push_back(o);
    }
    for (txd::Image& image : from.textures) picture(std::move(image), to);
    std::memcpy(to.centre, from.centre, sizeof(to.centre));
    to.radius = from.radius;
}

// One of SA-MP's own, whose shape this game has not: with this game's materials by the names of its textures, as in the
// world (materials.cpp), and in the same light as this game's.
void take_own(Sources& s, rwmodel::Model&& from, int most, umodel::Model& to) {
    runmesh::Mesh mesh;
    runmesh::build(from, false, mesh);
    to = umodel::Model{};
    to.id = from.id;
    to.name = std::move(from.name);
    const bool named = pakindex::wait();
    std::map<int, int> pictures;  // the original's, and where they are now
    for (const runmesh::Section& section : mesh.sections) {
        const rwmodel::Part& old = from.parts[section.part];
        umodel::Part part;
        part.first = static_cast<uint32_t>(to.indices.size());
        part.count = static_cast<uint32_t>(section.triangles.size());
        const uint32_t base = static_cast<uint32_t>(to.vertices.size());
        for (const int32_t i : section.triangles) to.indices.push_back(base + static_cast<uint32_t>(i));
        for (size_t i = 0; i < section.vertices.size(); ++i) {
            const runmesh::Vector &p = section.vertices[i], &n = section.normals[i];
            to.vertices.push_back({{p.x / 100, -p.y / 100, p.z / 100}, {n.x, -n.y, n.z}, {section.uvs[i].u, section.uvs[i].v}, 0xFFFFFFFF});
        }
        const matrules::Twin* twin = matrules::twin(section.txd, section.texture);
        const std::string path = twin    ? std::string("SanAndreas/") + twin->material
                                 : named ? pakindex::material_for(section.txd, section.texture, s.original.is_samps(section.txd))
                                         : std::string();
        if (!path.empty() && s.ours.cover("/Game/" + path, most, to, part)) {
            if (twin && twin->red > 0) part.tint[0] = twin->red, part.tint[1] = twin->green, part.tint[2] = twin->blue;
            for (size_t i = base; twin && i < to.vertices.size(); ++i)
                for (float& at : to.vertices[i].uv) at *= twin->tiling;
        } else {
            part.blended = old.translucent;
            part.cut = old.translucent ? 1.0f / 255.0f : 0.5f;
            if (old.texture >= 0) {
                const auto [it, fresh] = pictures.emplace(old.texture, static_cast<int>(to.textures.size()));
                if (fresh) picture(std::move(from.textures[static_cast<size_t>(old.texture)]), to);
                part.base = it->second;
            }
        }
        if (section.colour && section.colour != 0xFFFFFFFF) {  // ARGB
            for (int i = 0; i < 3; ++i) part.tint[i] *= std::pow(static_cast<float>(section.colour >> (16 - 8 * i) & 0xFF) / 255.0f, 2.2f);
            part.tint[3] *= static_cast<float>(section.colour >> 24) / 255.0f;
            part.blended |= part.tint[3] < 0.94f;
        }
        to.parts.push_back(part);
    }
    umodel::surround(to);
}

bool load(Sources& s, const Which& which, umodel::Model& out, std::string& why) {
    why = "this game has no mesh of it";
    if (s.open && s.ours.knows(which.first) && s.ours.load(which.first, which.second ? kFineTextures : kPlainTextures, out, why)) return true;
    if (!s.original_open) return false;
    rwmodel::Model old;
    std::vector<uint8_t> shape;
    {
        std::lock_guard<std::mutex> lock(s.original_mutex);
        std::string old_why;
        if (!s.original.load(which.first, old, old_why)) {
            why += "; the original: " + old_why;
            return false;
        }
        shape = s.original.collision(which.first);
    }
    if (s.open && !old.vehicle && which.first > 311) take_own(s, std::move(old), which.second ? kFineTextures : kPlainTextures, out);
    else take(std::move(old), out);
    if (!(s.open && s.ours.bounds(which.first, out.bounds)) && shape.size() >= 72) std::memcpy(out.bounds, &shape[56], sizeof(out.bounds));
    return true;
}

// SA-MP shows a yellow and black question mark for a number that neither the game nor SA-MP has a model for.
constexpr int kNoSuchModel = 18631;

bool nobody_has(Sources& s, int id) {
    if (!s.open || !s.original_open || id == kNoSuchModel || s.ours.lists(id)) return false;
    std::lock_guard<std::mutex> lock(s.original_mutex);
    return s.original.name_of(id).empty();
}

void reader() {
    static Sources sources;  // the first thread opens them, the others wait
    for (;;) {
        Which which;
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            g_wake.wait(lock, [] { return !g_queue.empty(); });
            which = g_queue.front();
            g_queue.pop_front();
        }
        const ULONGLONG began = GetTickCount64();
        auto model = std::make_shared<umodel::Model>();
        std::string why;
        bool ok = load(sources, which, *model, why);
        if (!ok && nobody_has(sources, which.first)) {
            SLOG("previews: there is no model %d: a question mark", which.first);
            *model = umodel::Model();
            ok = load(sources, {kNoSuchModel, which.second}, *model, why);
        }
        if (ok)
            SLOG("previews: model %d (%s%s%s): %zu vertices, %zu triangles, %zu parts, %zu textures, radius %.2f, %llu ms", which.first,
                 model->name.c_str(), model->lit ? "" : ", the original's", which.second ? ", fine" : "", model->vertices.size(),
                 model->indices.size() / 3, model->parts.size(), model->textures.size(), model->radius, GetTickCount64() - began);
        else
            SLOG("previews: model %d: %s", which.first, why.c_str());
        std::lock_guard<std::mutex> lock(g_mutex);
        g_read[which] = ok ? std::move(model) : nullptr;
    }
}

// --- render thread ---------------------------------------------------------------------------------------------

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
int g_frame = 0;
int g_uploads = 0;       // of this frame
bool g_reading = false;  // the threads run

struct Pipeline {
    bool tried = false, ok = false;
    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11InputLayout* layout = nullptr;
    ID3D11Buffer* constants = nullptr;
    ID3D11SamplerState* sampler = nullptr;
    ID3D11RasterizerState* raster = nullptr;
    ID3D11RasterizerState* nearer = nullptr;  // for what lies on something: a little towards the viewer
    ID3D11BlendState* opaque = nullptr;
    ID3D11BlendState* blend = nullptr;
    ID3D11DepthStencilState* depth = nullptr;
    ID3D11DepthStencilState* through = nullptr;  // for what is see-through: hides nothing
    ID3D11ShaderResourceView* white = nullptr;
    UINT samples = 1;
} g_p;

struct Constants {
    float mvp[16];
    float turn[16];   // from the model to the viewer's axes: x right, y up, z to the viewer
    float eye[4];     // where the viewer is in them; w: how much light there is
    float tint[4];
    float surface[4];  // metal, roughness, varnish; w: what has less alpha is not drawn
    float has[4];      // bumps, a packed texture; z: 0 as it is, 1 with light, 2 gives light itself; w: see-through
};

// SA-MP's previews have a plain white light from everywhere: a texture shows as it is. This game's textures have no light
// and shade painted on them, so models get a soft light from above and one from the viewer's upper left here, such that a
// surface facing the viewer still shows its texture about as it is.
const char kShader[] = R"(
cbuffer Constants : register(b0) {
    row_major float4x4 mvp;
    row_major float4x4 turn;
    float4 eye;
    float4 tint;
    float4 surface;
    float4 has;
};
struct In { float3 pos : POSITION; float3 normal : NORMAL; float2 uv : TEXCOORD0; float4 colour : COLOR0; };
struct Out { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 colour : COLOR0; float3 at : TEXCOORD1; float3 normal : NORMAL; };
Out vs(In i) {
    Out o;
    o.pos = mul(float4(i.pos, 1), mvp);
    o.uv = i.uv;
    o.colour = i.colour;
    o.at = mul(float4(i.pos, 1), turn).xyz;
    o.normal = mul(float4(i.normal, 0), turn).xyz;
    return o;
}
Texture2D base_map : register(t0);
Texture2D bump_map : register(t1);
Texture2D packed_map : register(t2);
SamplerState smooth : register(s0);

static const float3 kKey = normalize(float3(-0.5, 0.65, 0.75));

// What is around the model: a bright ceiling, a wide lamp where the light comes from, a dark floor.
float3 around(float3 d, float rough) {
    float up = d.y * 0.5 + 0.5;
    float3 c = lerp(float3(0.10, 0.10, 0.11), float3(0.78, 0.80, 0.84), smoothstep(0.5 - 0.5 * rough - 0.05, 0.5 + 0.5 * rough + 0.35, up));
    float lamp = saturate(dot(d, kKey));
    return c + 1.6 * pow(lamp, lerp(24, 2, rough)) * lerp(1, 0.35, rough);
}
float3 mirrored(float3 f0, float rough, float nv) {  // how much of it is seen (Karis, for phones)
    float4 r = rough * float4(-1, -0.0275, -0.572, 0.022) + float4(1, 0.0425, 1.04, -0.04);
    float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
    float2 ab = float2(-1.04, 1.04) * a + r.zw;
    return f0 * ab.x + ab.y;
}
float3 bent(float3 n, float3 at, float2 uv) {  // the normal with the bumps, along the texture's own axes
    float3 px = ddx(at), py = ddy(at);
    float2 ux = ddx(uv), uy = ddy(uv);
    float turn = ux.x * uy.y - uy.x * ux.y;
    if (abs(turn) < 0.01 * (dot(ux, ux) + dot(uy, uy))) return n;  // one line of the texture drawn over a face
    float s = turn >= 0 ? 1 : -1;
    float3 t = (px * uy.y - py * ux.y) * s, b = (py * ux.x - px * uy.x) * s;
    t -= n * dot(n, t);
    b -= n * dot(n, b);
    float tt = dot(t, t), bb = dot(b, b);
    if (tt < 1e-20 || bb < 1e-20) return n;
    float2 k = bump_map.Sample(smooth, uv).rg * 2 - 1;
    return normalize(t * rsqrt(tt) * k.x + b * rsqrt(bb) * k.y + n * sqrt(saturate(1 - dot(k, k))));
}
float4 ps(Out i) : SV_Target {
    float4 c = base_map.Sample(smooth, i.uv);
    if (has.z < 0.5) {
        c *= i.colour * tint;
        clip(c.a - surface.w);
        return c;
    }
    float alpha = c.a * tint.a;
    clip(alpha - surface.w);
    float3 base = pow(abs(c.rgb), 2.2) * tint.rgb;
    float3 light = base;
    if (has.z < 1.5) {
        float3 v = normalize(eye.xyz - i.at);
        float3 n = normalize(i.normal);
        float3 face = cross(ddx(i.at), ddy(i.at));
        face *= dot(face, v) < 0 ? -1 : 1;
        if (dot(n, face) < 0) n = -n;  // seen from behind
        float3 smooth_n = n;
        if (has.x > 0.5) n = bent(n, i.at, i.uv);
        float3 p = has.y > 0.5 ? packed_map.Sample(smooth, i.uv).rgb : float3(1, 1, 1);
        float metal = saturate(p.r * surface.x), rough = clamp(p.g * surface.y, 0.08, 1);
        float open = lerp(1, i.colour.r * p.b, 0.55);
        float nv = saturate(dot(n, v)) + 1e-4, nl = saturate(dot(n, kKey));
        float3 f0 = lerp(float3(0.04, 0.04, 0.04), base, metal);
        float3 matt = base * (1 - metal);
        light = matt * (lerp(float3(0.36, 0.36, 0.40), float3(0.84, 0.84, 0.82), n.y * 0.5 + 0.5) * open + 0.62 * nl);
        light += around(reflect(-v, n), rough) * mirrored(f0, rough, nv) * open;
        float3 h = normalize(kKey + v);
        float a2 = pow(rough, 4), nh = saturate(dot(n, h)), d = nh * nh * (a2 - 1) + 1;
        light += f0 * nl * min(a2 / (d * d), 24) * 0.12;
        if (surface.z > 0.5) {
            float cv = saturate(dot(smooth_n, v)) + 1e-4;
            light += 0.6 * around(reflect(-v, smooth_n), 0.05) * mirrored(float3(0.04, 0.04, 0.04), 0.05, cv) * open;
        }
        if (has.w > 0.5) alpha = saturate(alpha + 0.6 * dot(around(reflect(-v, n), rough) * mirrored(f0, rough, nv), 0.333));
    }
    light *= eye.w;
    light = light < 0.75 ? light : 0.75 + 0.25 * (1 - exp((0.75 - light) / 0.25));  // towards white, never over it
    return float4(pow(abs(light), 1 / 2.2), has.w > 0.5 ? alpha : 1);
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
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    static_assert(sizeof(umodel::Vertex) == 36, "the layout above");
    ok = ok && SUCCEEDED(g_device->CreateInputLayout(layout, 4, vs->GetBufferPointer(), vs->GetBufferSize(), &g_p.layout));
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
    rd.DepthBias = -64;
    rd.SlopeScaledDepthBias = -1;
    ok = ok && SUCCEEDED(g_device->CreateRasterizerState(&rd, &g_p.nearer));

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
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    ok = ok && SUCCEEDED(g_device->CreateDepthStencilState(&dd, &g_p.through));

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
    case txd::Format::BC5: desc.Format = DXGI_FORMAT_BC5_UNORM, block = 16; break;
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

struct GpuTexture {
    ID3D11ShaderResourceView* view = nullptr;
    GpuTexture() = default;
    GpuTexture(const GpuTexture&) = delete;
    GpuTexture& operator=(const GpuTexture&) = delete;
    ~GpuTexture() { release(view); }
};

struct GpuModel : umodel::Shape {
    std::vector<umodel::Part> parts;
    bool lit = true;
    int colour1 = 1, colour2 = 1;
    ID3D11Buffer* vertices = nullptr;
    ID3D11Buffer* indices = nullptr;
    std::vector<std::shared_ptr<GpuTexture>> textures;
    int used = 0;
    ~GpuModel() {
        release(vertices);
        release(indices);
    }
    ID3D11ShaderResourceView* view(int texture) const {
        return texture >= 0 && texture < static_cast<int>(textures.size()) ? textures[static_cast<size_t>(texture)]->view : nullptr;
    }
};

std::map<Which, std::unique_ptr<GpuModel>> g_models;
std::map<std::string, std::weak_ptr<GpuTexture>> g_textures;  // many models of this game share some
std::set<Which> g_asked, g_missing;

std::shared_ptr<GpuTexture> texture_for(const umodel::Texture& t) {
    const std::string key = t.path + "@" + std::to_string(t.image.width);
    if (!t.path.empty())
        if (const auto it = g_textures.find(key); it != g_textures.end())
            if (auto known = it->second.lock()) return known;
    auto g = std::make_shared<GpuTexture>();
    g->view = make_texture(t.image);
    if (!t.path.empty()) g_textures[key] = g;
    return g;
}

std::unique_ptr<GpuModel> upload(const umodel::Model& m) {
    auto g = std::make_unique<GpuModel>();
    static_cast<umodel::Shape&>(*g) = m;
    g->radius = std::max(m.radius, 0.01f);
    g->parts = m.parts;
    g->lit = m.lit;
    g->colour1 = m.colour1;
    g->colour2 = m.colour2;
    D3D11_BUFFER_DESC bd = {};
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.ByteWidth = static_cast<UINT>(m.vertices.size() * sizeof(umodel::Vertex));
    D3D11_SUBRESOURCE_DATA init = {m.vertices.data(), 0, 0};
    if (FAILED(g_device->CreateBuffer(&bd, &init, &g->vertices))) return nullptr;
    bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
    bd.ByteWidth = static_cast<UINT>(m.indices.size() * sizeof(uint32_t));
    init.pSysMem = m.indices.data();
    if (FAILED(g_device->CreateBuffer(&bd, &init, &g->indices))) return nullptr;
    for (const auto& t : m.textures) g->textures.push_back(texture_for(*t));
    return g;
}

// The model, once read and on the GPU; asks the reading threads for it the first time.
GpuModel* model_for(const Which& which) {
    const auto it = g_models.find(which);
    if (it != g_models.end()) return it->second.get();
    if (g_missing.count(which)) return nullptr;
    if (g_asked.insert(which).second) {
        if (!g_reading) {
            g_reading = true;
            for (int i = 0; i < kReaders; ++i) std::thread(reader).detach();
        }
        std::lock_guard<std::mutex> lock(g_mutex);
        g_queue.push_back(which);
        g_wake.notify_one();
        return nullptr;
    }
    if (g_uploads >= kUploads) return nullptr;  // in one of the next frames: a page full of them at once is a hitch
    std::shared_ptr<umodel::Model> read;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        const auto r = g_read.find(which);
        if (r == g_read.end()) return nullptr;
        read = r->second;
        g_read.erase(r);
    }
    ++g_uploads;
    std::unique_ptr<GpuModel> g = read ? upload(*read) : nullptr;
    if (!g) {
        g_missing.insert(which);
        return nullptr;
    }
    return g_models.emplace(which, std::move(g)).first->second.get();
}

struct Key {
    Which model;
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
    void finished() {  // drawn once and for all: what it was drawn with is several times its own size
        release(target);
        release(target_texture);
        release(depth);
        release(depth_texture);
    }
    ~Picture() {
        finished();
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

// Turned about x, then y, then z (degrees).
void transform(const Key& k, const GpuModel& g, Constants& out) {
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
    const umodel::Stand at = umodel::stand(g, k.zoom, r);
    const float d = at.away, middle = d - (r[3] * g.centre[0] + r[4] * g.centre[1] + r[5] * g.centre[2]);  // how far its middle is
    const float n = std::max(0.01f, middle - g.radius * 1.01f), f = std::max(n, middle + g.radius * 1.01f) + 0.1f;
    const float turn[16] = {r[0], r[3], r[6], 0, r[1], r[4], r[7], 0, r[2], r[5], r[8], 0, 0, 0, 0, 1};  // R transposed
    // Up is +Z, right is -X: x' = -x, y' = z, depth = d - y.
    const float view[16] = {-1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0, -at.x, at.z, d, 1};
    const float s = 1 / kViewWindow;
    const float project[16] = {s, 0, 0, 0, 0, s, 0, 0, 0, 0, f / (f - n), 1, 0, 0, -n * f / (f - n), 0};
    float m[16];
    // For the light: x to the viewer's right, y up, z towards the viewer; the model's origin is where they start.
    const float axes[16] = {-1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1};
    multiply(turn, axes, out.turn);
    out.eye[0] = at.x;
    out.eye[1] = -at.z;
    out.eye[2] = d;
    multiply(turn, view, m);
    multiply(m, project, out.mvp);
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
    transform(k, g, c);
    const int paints[5] = {0, k.colour1 >= 0 ? k.colour1 : g.colour1, k.colour2 >= 0 ? k.colour2 : g.colour2,
                           k.colour1 >= 0 ? k.colour1 : g.colour1, k.colour2 >= 0 ? k.colour2 : g.colour2};
    for (int pass = 0; pass < 2; ++pass) {
        g_context->OMSetBlendState(pass ? g_p.blend : g_p.opaque, nullptr, 0xFFFFFFFF);
        // The original's see-through parts hide what is drawn behind them after them, as in samp.dll's picture.
        g_context->OMSetDepthStencilState(pass && g.lit ? g_p.through : g_p.depth, 0);
        g_context->RSSetState(pass && g.lit ? g_p.nearer : g_p.raster);
        for (const umodel::Part& part : g.parts) {
            if (part.blended != (pass == 1)) continue;
            std::memcpy(c.tint, part.tint, sizeof(c.tint));
            if (part.paint) {
                float colour[4];
                rgba(rwmodel::vehicle_colour(paints[part.paint]), colour);
                for (int i = 0; i < 3; ++i) c.tint[i] = g.lit ? c.tint[i] * std::pow(colour[i], 2.2f) : colour[i];
            }
            ID3D11ShaderResourceView* const views[3] = {g.view(part.base) ? g.view(part.base) : g_p.white, g.view(part.bumps), g.view(part.packed)};
            c.eye[3] = part.coat || part.bright || (g.vehicle && part.blended) ? 1.0f : 1.5f;  // the paint is SA's own; the rest is made for a bright day
            c.surface[0] = part.metal;
            c.surface[1] = part.rough;
            c.surface[2] = part.coat ? 1.0f : 0.0f;
            c.surface[3] = part.cut;
            c.has[0] = views[1] ? 1.0f : 0.0f;
            c.has[1] = views[2] ? 1.0f : 0.0f;
            c.has[2] = !g.lit ? 0.0f : part.bright ? 2.0f : 1.0f;
            c.has[3] = pass ? 1.0f : 0.0f;
            g_context->UpdateSubresource(g_p.constants, 0, nullptr, &c, 0, 0);
            g_context->PSSetShaderResources(0, 3, views);
            g_context->DrawIndexed(part.count, part.first, 0);
        }
    }
    if (g_p.samples > 1) g_context->ResolveSubresource(p.shown_texture, 0, p.target_texture, 0, DXGI_FORMAT_R8G8B8A8_UNORM);
    g_context->OMSetRenderTargets(0, nullptr, nullptr);  // not a target while its levels are made
    g_context->GenerateMips(p.shown);
    p.finished();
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
    ID3D11ShaderResourceView* ps_views[3] = {};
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
        c->PSGetShaderResources(0, 3, ps_views);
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
        c->PSSetShaderResources(0, 3, ps_views);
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
        for (auto*& v : ps_views) release(v);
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
    for (auto it = g_textures.begin(); it != g_textures.end();) {
        if (it->second.expired()) it = g_textures.erase(it);
        else ++it;
    }
}

}  // namespace

void set_game(const std::wstring& pak, const std::wstring& oodle) {
    g_pak = pak;
    g_oodle = oodle;
}

bool draw(ImDrawList* dl, const Look& look, const ImVec2& a, const ImVec2& b, const ImVec2& uv0, const ImVec2& uv1,
          uint32_t colour) {
    if (!g_device || (g_p.tried && !g_p.ok) || look.model < 0) return false;
    const bool fine = std::max(std::fabs(b.x - a.x), std::fabs(b.y - a.y)) >= kFineFrom;
    const Which which{look.model, fine};
    GpuModel* g = model_for(which);
    if (!g) return false;
    const auto side = [](float pixels) { return std::clamp(static_cast<int>(std::ceil(std::fabs(pixels) / 8)) * 8, 16, kMostSide); };
    Key k{which, look.rot[0], look.rot[1], look.rot[2], look.zoom, look.colour1, look.colour2, look.back,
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

int waiting() {
    int n = 0;
    for (const Which& w : g_asked) n += !g_models.count(w) && !g_missing.count(w);
    return n;
}

void render(ID3D11Device* device, ID3D11DeviceContext* context) {
    g_device = device;
    g_context = context;
    ++g_frame;
    g_uploads = 0;
    bool any = false;
    for (const auto& [k, p] : g_pictures) any |= !p->drawn;
    if (any && g_p.ok) {
        Saved saved;
        saved.take(context);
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
            const UINT stride = sizeof(umodel::Vertex), offset = 0;
            context->IASetVertexBuffers(0, 1, &m->second->vertices, &stride, &offset);
            context->IASetIndexBuffer(m->second->indices, DXGI_FORMAT_R32_UINT, 0);
            paint(*p, k, *m->second);
        }
        saved.put_back(context);
    }
    if (g_frame % 60 == 0) forget_old();
}

}  // namespace sampde::previews
