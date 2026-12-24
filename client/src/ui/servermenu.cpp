#include "ui/servermenu.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

#include "log.h"
#include "ui/overlay.h"
#include "ui/safont.h"
#include "ui/theme.h"

namespace sampde::servermenu {
namespace {

using net::msg::MenuCreate;

// CMenuSystem::DisplayStandardMenu (gta_sa.exe 0x580E00) and CMenuManager::DrawWindow (0x573EE0), in SA's 640 x 448.
constexpr float kAround = 20, kInside = 10;         // the box is wider than its columns by this, the text starts so far in
constexpr float kHeight = 50, kHeadedHeight = 70;   // of the box without its rows
constexpr float kTop = 20, kHeadedTop = 40;         // the first row under the box's top
constexpr float kStep = 16;                         // from row to row
constexpr float kTitleAbove = 16;                   // the title sits on the box's upper edge
constexpr float kLetterW = 0.52f, kLetterH = 1.0f, kNarrower = 0.05f;
constexpr int kBoxAlpha = 190;
constexpr ImU32 kTitle = IM_COL32(225, 225, 225, 255), kHeader = IM_COL32(186, 186, 186, 255);
constexpr ImU32 kChosen = IM_COL32(172, 203, 241, 255);  // SA's light blue
constexpr ImU32 kOpen = IM_COL32(134, 156, 184, 255);    // its night blue is hard to read on the dark box: lighter here
constexpr ImU32 kClosed = IM_COL32(112, 112, 112, 255);

struct Shown {
    MenuCreate menu;
    int count = 0, chosen = 0;
    bool on = false;
};

// Game thread.
std::map<int, MenuCreate> g_menus;
int g_id = -1;  // the one on the screen
Rows g_rows;

std::mutex g_mutex;
Shown g_shared;  // under g_mutex

// Render thread.
float g_alpha = 0;

void share(bool on) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_shared.on = on;
    if (!on) return;
    g_shared.menu = g_menus[g_id];
    g_shared.count = g_rows.count();
    g_shared.chosen = g_rows.chosen();
}

safont::Style style(int font, float letter_w, float letter_h, ImU32 colour, float right, float sx, float sy) {
    safont::Style s;
    s.font = font;
    s.scale_x = letter_w * sx;
    s.scale_y = letter_h * sy;
    s.wrap = right;
    s.colour = colour;
    return s;
}

}  // namespace

void create(const MenuCreate& menu) {
    if (g_id == menu.id) hide(menu.id);
    g_menus[menu.id] = menu;
}

void show(int id) {
    const auto it = g_menus.find(id);
    if (it == g_menus.end()) {
        SLOG("servermenu: the server shows menu %d, which it has not sent", id);
        return;
    }
    g_id = id;
    g_rows.set(it->second.rows[0], it->second.row_enabled, it->second.enabled);
    share(true);
}

void hide(int id) {
    if (g_id < 0 || g_id != id) return;
    g_id = -1;
    share(false);
}

void clear() {
    hide(g_id);
    g_menus.clear();
}

Asks update(const Keys& keys) {
    if (g_id < 0) {
        g_rows.hold(keys);
        return {};
    }
    const int before = g_rows.chosen();
    const Asks asks = g_rows.step(keys);
    if (asks.over) hide(g_id);
    else if (g_rows.chosen() != before) share(true);
    return asks;
}

void draw(const overlay::Frame& f) {
    static Shown shown;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if (g_shared.on) shown = g_shared;
        else shown.on = false;
    }
    g_alpha = theme::glide(g_alpha * 255, shown.on ? 255.0f : 0.0f, 24.0f, f.dt) / 255;
    if (g_alpha <= 0.004f || !safont::ready()) return;
    const float sx = f.width / 640, sy = f.height / 448;
    const MenuCreate& m = shown.menu;
    // samp.dll gives SA the average width for the box, then both columns the width of the first.
    const float column = std::floor(m.width[0]);
    const bool headed = !m.header[0].empty() || (m.columns > 1 && !m.header[1].empty());
    const float width = column * static_cast<float>(m.columns) + kAround;
    const float height = (headed ? kHeadedHeight : kHeight) + static_cast<float>(shown.count) * kStep;
    const ImVec2 a(m.x * sx, m.y * sy), b((m.x + width) * sx, (m.y + height) * sy);
    const auto paint = [](ImU32 colour) { return theme::fade(colour, g_alpha); };
    f.draw->AddRectFilled(a, b, IM_COL32(0, 0, 0, static_cast<int>(kBoxAlpha * g_alpha)), std::round(6 * f.scale));

    const float first = m.y + (headed ? kHeadedTop : kTop);
    if (shown.count > 0) {  // the chosen row is seen by more than its colour
        const float top = (first + static_cast<float>(shown.chosen) * kStep) * sy, pad = kInside / 2 * sx;
        f.draw->AddRectFilled(ImVec2(a.x + pad, std::round(top + sy)), ImVec2(b.x - pad, std::round(top + (kStep + 1) * sy)),
                              paint(IM_COL32(172, 203, 241, 38)), std::round(4 * f.scale));
    }

    safont::Queue letters;
    safont::Style title = style(0, 1.0f, 1.4f, paint(kTitle), b.x, sx, sy);
    title.outline = 2;
    title.outline_x = 2 * sx;
    title.outline_y = 2 * sy;
    title.back_colour = paint(IM_COL32(0, 0, 0, 255));
    letters.text(f.draw, a.x + kInside * sx, a.y - kTitleAbove * sy, m.title, title);

    for (int c = 0; c < m.columns; ++c) {
        const float x = (m.x + kInside + static_cast<float>(c) * column) * sx;
        const auto put = [&](float y, const std::string& text, ImU32 colour, bool fits) {
            if (text.empty()) return;
            safont::Style s = style(1, kLetterW, kLetterH, paint(colour), b.x, sx, sy);
            s.shadow_x = 2 * sx;
            s.shadow_y = 2 * sy;
            s.back_colour = paint(IM_COL32(0, 0, 0, 255));
            for (float w = kLetterW; fits && w > kNarrower && safont::width(text, s) > column * sx;)
                s.scale_x = (w -= kNarrower) * sx;
            letters.text(f.draw, x, y * sy, text, s);
        };
        put(m.y + kTop, m.header[c], kHeader, false);
        for (int row = 0; row < shown.count && row < static_cast<int>(m.rows[c].size()); ++row) {
            const bool open = m.row_enabled[row];
            put(first + static_cast<float>(row) * kStep, m.rows[c][static_cast<size_t>(row)],
                open && row == shown.chosen ? kChosen : open ? kOpen : kClosed, true);
        }
    }
    letters.flush(f.draw);
}

}  // namespace sampde::servermenu
