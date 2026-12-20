#include "ui/netstats.h"

#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>

#include "ui/overlay.h"
#include "ui/theme.h"

namespace sampde::netstats {
namespace {

std::atomic<bool> g_visible{false};
std::mutex g_mutex;
Figures g_figures;

}  // namespace

void toggle() { g_visible = !g_visible; }

bool visible() { return g_visible; }

void publish(const Figures& figures) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_figures = figures;
}

void draw(const overlay::Frame& f) {
    static float alpha = 0, frames = 0, time = 0, fps = 0, slowest = 0, worst = 0;
    frames += 1;
    time += f.dt;
    slowest = std::max(slowest, f.dt);
    if (time >= 0.5f) {
        fps = frames / time;
        worst = slowest * 1000;
        frames = time = slowest = 0;
    }
    alpha = theme::glide(alpha, g_visible ? 255.0f : 0.0f, 26.0f, f.dt);
    if (alpha <= 0) return;

    Figures n;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        n = g_figures;
    }
    constexpr int kRows = 7;
    struct Row {
        const char* name;
        char value[48];
    } rows[kRows] = {{"FPS", ""},    {"Самый долгий кадр", ""}, {"Пинг", ""},      {"Приём", ""},
                     {"Отдача", ""}, {"Потеряно", ""},          {"Отправлено заново", ""}};
    const auto u = [](uint64_t v) { return static_cast<unsigned long long>(v); };
    snprintf(rows[0].value, 48, "%.0f", fps);
    snprintf(rows[1].value, 48, "%.0f мс", worst);
    if (n.online) {
        snprintf(rows[2].value, 48, "%u мс", n.ping);
        snprintf(rows[3].value, 48, "%.1f КБ/с", n.in_kb);
        snprintf(rows[4].value, 48, "%.1f КБ/с", n.out_kb);
        snprintf(rows[5].value, 48, "%llu из %llu", u(n.lost), u(n.received + n.lost));
        snprintf(rows[6].value, 48, "%llu из %llu", u(n.resent), u(n.sent));
    } else {
        for (int i = 2; i < kRows; ++i) snprintf(rows[i].value, 48, "-");
    }

    const float s = f.ui, size = std::round(f.font.text->FontSize * 0.85f), step = std::round(26 * s), pad = std::round(16 * s);
    const float shown = alpha / 255;
    const ImVec2 a(std::round(12 * s), std::round(f.height * 0.42f));
    const ImVec2 b(a.x + std::round(310 * s), a.y + step * kRows + pad);
    theme::panel(f.draw, a, b, 8 * s, s, shown);
    float y = a.y + pad / 2 + step / 2;
    for (const Row& row : rows) {
        const float top = theme::top_of(f.font.text, size, y);
        f.draw->AddText(f.font.text, size, ImVec2(a.x + pad, top), theme::fade(theme::kGrey, shown), row.name);
        f.draw->AddText(f.font.text, size, ImVec2(std::round(b.x - pad - theme::width(f.font.text, size, row.value)), top),
                        theme::fade(theme::kWhite, shown), row.value);
        y += step;
    }
}

}  // namespace sampde::netstats
