#include "ui/curtain.h"

#include <d3d11.h>
#include <imgui.h>

#include <algorithm>
#include <atomic>

#include "log.h"
#include "ui/theme.h"

namespace sampde::curtain {
namespace {

constexpr double kKeepEvery = 0.04;   // a picture this old is still the last one to the eye
constexpr double kHold = 0.06;        // a change that is over by then goes unseen
constexpr float kDarken = 0.22f, kBrighten = 0.25f;  // seconds
constexpr float kStraightOn = 0.7f;   // hardly dimmed yet: the new place follows at once
constexpr float kLongestStep = 0.034f;  // of a frame, or the first one after a hitch would do it all
constexpr double kAtMost = 8.0;       // whatever happens to who closed it

std::atomic<bool> g_watch{false}, g_closed{false}, g_dark{false};

// Render thread state.
ID3D11DeviceContext* g_context = nullptr;
ID3D11Texture2D* g_kept = nullptr;
ID3D11ShaderResourceView* g_view = nullptr;
D3D11_TEXTURE2D_DESC g_of = {};
bool g_have = false;       // there is a picture of the world in it
double g_kept_at = 0;
bool g_was_closed = false;
double g_since = 0;
float g_light = 1.0f;      // 1: nothing is hidden

void drop() {
    if (g_view) g_view->Release();
    if (g_kept) g_kept->Release();
    g_view = nullptr;
    g_kept = nullptr;
    g_have = false;
}

bool make(ID3D11Device* device, const D3D11_TEXTURE2D_DESC& desc) {
    if (g_kept && g_of.Width == desc.Width && g_of.Height == desc.Height && g_of.Format == desc.Format) return true;
    drop();
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = desc.Width;
    d.Height = desc.Height;
    d.MipLevels = d.ArraySize = 1;
    d.Format = desc.Format;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(device->CreateTexture2D(&d, nullptr, &g_kept)) || FAILED(device->CreateShaderResourceView(g_kept, nullptr, &g_view))) {
        drop();
        return false;
    }
    g_of = d;
    return true;
}

// The game leaves anything in the alpha of its picture.
void as_it_is(const ImDrawList*, const ImDrawCmd*) { g_context->OMSetBlendState(nullptr, nullptr, 0xffffffff); }

}  // namespace

void watch(bool on) { g_watch = on; }

void close(bool dark) {
    g_dark = dark;
    g_closed = true;
}

void open() { g_closed = false; }

bool closed() { return g_closed; }

void keep(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* back, const D3D11_TEXTURE2D_DESC& desc, double now) {
    if (g_closed) return;
    if (!g_watch) {
        if (g_kept && g_light >= 1.0f) drop();
        return;
    }
    if (now - g_kept_at < kKeepEvery && g_have) return;
    static bool failed = false;
    if (failed) return;
    if (!make(device, desc)) {
        failed = true;
        SLOG("curtain: the last picture cannot be kept, a change of place goes through the dark");
        return;
    }
    g_context = context;
    if (desc.SampleDesc.Count > 1) context->ResolveSubresource(g_kept, 0, back, 0, desc.Format);
    else context->CopyResource(g_kept, back);
    g_have = true;
    g_kept_at = now;
}

void forget() { g_have = false; }

void draw(const overlay::Frame& f) {
    const bool shut = g_closed;
    const float step = std::min(f.dt, kLongestStep);
    const ImVec2 corner(f.width, f.height);
    if (shut) {
        if (!g_was_closed) g_since = f.time;
        g_was_closed = true;
        if (f.time - g_since > kAtMost) {
            SLOG("curtain: closed for too long");
            g_closed = false;
        }
        if (g_dark || !g_have) g_light = 0;
        else if (f.time - g_since > kHold || g_light < 1.0f) g_light = std::max(0.0f, g_light - step / kDarken);
        if (g_light > 0) {
            const int c = static_cast<int>(255.0f * theme::ease(g_light) + 0.5f);
            f.draw->AddCallback(&as_it_is, nullptr);
            f.draw->AddImage(reinterpret_cast<ImTextureID>(g_view), ImVec2(0, 0), corner, ImVec2(0, 0), ImVec2(1, 1), IM_COL32(c, c, c, 255));
            f.draw->AddCallback(ImDrawCallback_ResetRenderState, nullptr);
        } else {
            f.draw->AddRectFilled(ImVec2(0, 0), corner, IM_COL32(0, 0, 0, 255));
        }
        return;
    }
    if (g_was_closed && g_light >= kStraightOn) g_light = 1.0f;
    g_was_closed = false;
    if (g_light >= 1.0f) return;
    f.draw->AddRectFilled(ImVec2(0, 0), corner, theme::fade(IM_COL32(0, 0, 0, 255), 1.0f - theme::ease(g_light)));
    g_light = std::min(1.0f, g_light + step / kBrighten);
}

}  // namespace sampde::curtain
