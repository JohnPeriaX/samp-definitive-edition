#include "ui/nowplaying.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <mutex>

#include "ui/overlay.h"
#include "ui/text.h"
#include "ui/theme.h"

namespace sampde::nowplaying {
namespace {

constexpr float kLeft = 15, kUp = 20;  // SA-MP's place, from the left and up from the bottom
constexpr float kSize = 0.8f;          // of the chat's letters
constexpr float kAlpha = 0.6f;

std::mutex g_mutex;
std::string g_shared;  // under g_mutex

}  // namespace

void set(const std::string& title, const std::string& station) {
    std::string line = title.empty() || station.empty() ? std::string() : title + " - " + station;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_shared = std::move(line);
}

void draw(const overlay::Frame& f) {
    static std::string line;
    static float seen = 0;
    bool on = false;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        on = !g_shared.empty();
        if (on) line = g_shared;
    }
    seen = theme::glide(seen * 255, on ? 255.0f : 0.0f, 12.0f, f.dt) / 255;
    if (seen < 0.01f || line.empty()) return;
    ImFont* const font = f.font.chat;
    const float size = std::round(font->FontSize * kSize);
    const float left = std::round(kLeft * f.ui);
    text::Rich rich = {{0xFFFFFF, line}};
    text::Paint paint;
    paint.edge = std::max(1.0f, std::round(f.ui));
    paint.alpha = kAlpha * seen;
    text::draw(f.draw, font, size, ImVec2(left, std::round(f.height - kUp * f.ui)), rich, paint);
}

}  // namespace sampde::nowplaying
