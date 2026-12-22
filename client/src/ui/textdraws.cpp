#include "ui/textdraws.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <atomic>
#include <bitset>
#include <map>
#include <mutex>

#include "log.h"
#include "ui/chat.h"
#include "ui/dialog.h"
#include "ui/palette.h"
#include "ui/overlay.h"
#include "ui/previews.h"
#include "ui/safont.h"
#include "ui/sprites.h"

namespace sampde::textdraws {
namespace {

constexpr int kStyles = 16;

// SA-MP shows game texts with SA's big messages. These are the same looks as text draws, from fixes.inc, which
// also gives styles 7..15 (vehicle name, zone name, radio, money, stunt, clock, help box).
struct GameTextStyle {
    float x, y, letter_w, letter_h;
    uint8_t align;
    uint32_t rgba;
    uint8_t shadow, outline, font;
    bool proportional, box;
    uint32_t box_rgba;
    float size_x, size_y;
};
constexpr GameTextStyle kGameText[kStyles] = {
    {320.0f, 214.0f, 1.3f, 3.6f, 2, 0x906210FF, 0, 2, 3, true, true, 0, 200.0f, 620.0f},
    {620.0f, 310.0f, 1.0f, 2.6f, 3, 0x906210FF, 0, 2, 3, true, true, 0, 10.0f, 200.0f},
    {320.0f, 156.0f, 2.1f, 4.2f, 2, 0xE1E1E1FF, 0, 3, 0, true, true, 0, 200.0f, 620.0f},
    {320.0f, 154.5f, 0.6f, 2.75f, 2, 0x906210FF, 0, 2, 2, true, true, 0, 200.0f, 620.0f},
    {320.0f, 115.5f, 0.6f, 2.75f, 2, 0x906210FF, 0, 2, 2, true, true, 0, 200.0f, 620.0f},
    {320.0f, 217.0f, 0.6f, 2.75f, 2, 0xE1E1E1FF, 0, 2, 2, true, true, 0, 200.0f, 620.0f},
    {320.0f, 60.0f, 1.0f, 3.6f, 2, 0xACCBF1FF, 0, 2, 3, true, true, 0, 200.0f, 620.0f},
    {608.0f, 344.0f, 1.0f, 3.0f, 3, 0x36682CFF, 0, 2, 2, true, true, 0, 10.0f, 200.0f},
    {608.0f, 385.8f, 1.2f, 3.8f, 3, 0xACCBF1FF, 0, 2, 0, true, true, 0, 10.0f, 200.0f},
    {320.0f, 22.0f, 0.6f, 1.8f, 2, 0x906210FF, 0, 1, 2, true, true, 0, 200.0f, 620.0f},
    {320.0f, 22.0f, 0.6f, 1.8f, 2, 0x969696FF, 0, 1, 2, true, true, 0, 200.0f, 620.0f},
    {608.0f, 77.0f, 0.55f, 2.2f, 3, 0x36682CFF, 0, 2, 3, false, true, 0, 10.0f, 200.0f},
    {608.0f, 77.0f, 0.55f, 2.2f, 3, 0xB4191DFF, 0, 2, 3, false, true, 0, 10.0f, 200.0f},
    {380.0f, 341.15f, 0.58f, 2.42f, 2, 0xDDDDDBFF, 2, 0, 1, true, true, 0, 40.0f, 460.0f},
    {608.0f, 22.0f, 0.55f, 2.2f, 3, 0xC3C3C3FF, 0, 2, 3, false, false, 0, 400.0f, 20.0f},
    {34.0f, 28.0f, 0.52f, 2.2f, 1, 0xFFFFFF96, 0, 0, 1, true, true, 0x00000080, 230.5f, 200.0f},
};

uint32_t from_rgba(uint32_t v) { return IM_COL32(v >> 24, (v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF); }

Def game_text_def(int style, const std::string& text) {
    const GameTextStyle& g = kGameText[style];
    Def d;
    d.x = g.x;
    d.y = g.y;
    d.letter_w = g.letter_w;
    d.letter_h = g.letter_h;
    d.align = g.align;
    d.letter_colour = from_rgba(g.rgba);
    d.shadow = g.shadow;
    d.outline = g.outline;
    d.back_colour = IM_COL32(0, 0, 0, 0xAA);
    d.font = g.font;
    d.proportional = g.proportional;
    d.box = g.box;
    d.box_colour = from_rgba(g.box_rgba);
    d.size_x = g.size_x;
    d.size_y = g.size_y;
    d.text = text;
    return d;
}

struct GameText {
    std::string text;
    ULONGLONG until = 0;
};

// Shared between the game thread and the render thread.
std::mutex g_mutex;
std::map<uint16_t, Def> g_shared;   // under g_mutex
GameText g_shared_texts[kStyles];   // under g_mutex
uint64_t g_shared_version = 1;      // under g_mutex
std::vector<uint16_t> g_clicks;     // under g_mutex
std::atomic<bool> g_selecting{false};
std::atomic<uint32_t> g_hover{0};

// Game thread.
std::bitset<256> g_swallowed;

// Render thread.
std::map<uint16_t, Def> g_draws;
GameText g_texts[kStyles];
uint64_t g_version = 0;

safont::Style style_of(const Def& d, float w, float h, uint32_t colour) {
    const float sx = w / 640.0f, sy = h / 448.0f;
    safont::Style s;
    s.font = std::min<int>(d.font, 3);
    s.scale_x = d.letter_w * sx;
    s.scale_y = d.letter_h * sy * 0.5f;
    s.proportional = d.proportional;
    s.align = d.align == 2 ? safont::kCentre : d.align == 3 ? safont::kRight : safont::kLeft;
    // SA-MP gives CFont the text size: the right edge of left aligned text (x) and the width of centred text (y).
    // Right aligned text goes by CFont's own right wrap, which samp.dll never sets: the game's HUD leaves it at 0, so
    // such a text breaks only at the screen's left edge and its box reaches there.
    s.wrap = s.align == safont::kCentre ? d.size_y * sx : s.align == safont::kRight ? 0.0f : d.size_x * sx;
    s.colour = colour;
    // CFont keeps both as signed bytes (SetEdge 0x719590, read by movsx): a server's 255 is -1, letters one unit
    // narrower with a thin outline still drawn (PrintString draws it when the edge is not 0), not 255 units wider.
    const int8_t outline = static_cast<int8_t>(d.outline), shadow = static_cast<int8_t>(d.shadow);
    s.outline = outline;
    // CFont stretches both with the screen: one unit of the 640x448.
    s.outline_x = static_cast<float>(outline) * sx;
    s.outline_y = static_cast<float>(outline) * sy;
    s.shadow_x = static_cast<float>(shadow) * sx;
    s.shadow_y = static_cast<float>(shadow) * sy;
    s.back_colour = d.back_colour;
    s.box = d.box;
    s.box_colour = d.box_colour;
    s.margin_x = s.margin_y = 4.0f;  // pixels on every screen
    return s;
}

// The rectangle of a sprite or a model: its size may be negative, which mirrors it.
safont::Rect sprite_rect(const Def& d, float w, float h, bool& flip_x, bool& flip_y) {
    const float sx = w / 640.0f, sy = h / 448.0f;
    float x0 = d.x * sx, y0 = d.y * sy, x1 = x0 + d.size_x * sx, y1 = y0 + d.size_y * sy;
    flip_x = x1 < x0;
    flip_y = y1 < y0;
    if (flip_x) std::swap(x0, x1);
    if (flip_y) std::swap(y0, y1);
    return safont::Rect{x0, y0, x1, y1};
}

// The area samp.dll takes for a click, in whole pixels as it keeps them. A sprite or model: its rectangle, which a
// negative size turns inside out. Text: its text size, not the letters; the heights scale with the screen's width.
safont::Rect rect_of(const Def& d, float w, float h) {
    const float kx = w / 640.0f, ky = h / 448.0f;
    if (d.font >= 4) {
        const float left = std::trunc(d.x * kx), top = std::trunc(d.y * ky);
        return safont::Rect{left, top, std::trunc(left + d.size_x * kx), std::trunc(top + d.size_y * ky)};
    }
    const float x = w - (640.0f - d.x) * kx, y = h - (448.0f - d.y) * ky;  // where it prints the text
    const float wrap = w * d.size_x / 640.0f, centre = w * d.size_y / 640.0f;
    if (d.align == 3) return safont::Rect{std::trunc(2 * x - wrap), std::trunc(y), std::trunc(x), std::trunc(y + centre)};
    if (d.align == 2) {
        const float left = std::trunc(x - centre * 0.5f);
        return safont::Rect{left, std::trunc(y), left + std::trunc(centre), std::trunc(y + wrap)};
    }
    return safont::Rect{std::trunc(x), std::trunc(y), std::trunc(wrap), std::trunc(y + centre)};
}

void draw_sprite(ImDrawList* dl, const Def& d, float w, float h, uint32_t colour) {
    bool fx = false, fy = false;
    const safont::Rect r = sprite_rect(d, w, h, fx, fy);
    if (!(colour >> 24) || r.x1 - r.x0 < 0.5f || r.y1 - r.y0 < 0.5f) return;
    const size_t colon = d.text.find(':');
    const std::string dictionary = colon == std::string::npos ? std::string() : d.text.substr(0, colon);
    const std::string name = colon == std::string::npos ? d.text : d.text.substr(colon + 1);
    const ImVec2 uv0(fx ? 1.0f : 0.0f, fy ? 1.0f : 0.0f), uv1(fx ? 0.0f : 1.0f, fy ? 0.0f : 1.0f);
    if (sprites::draw(dl, dictionary, name, ImVec2(r.x0, r.y0), ImVec2(r.x1, r.y1), uv0, uv1, colour)) return;
    static std::map<std::string, ULONGLONG> missing;  // told after a while: it may still be on its way from the files
    if (missing.size() >= 64 && !missing.count(d.text)) return;
    ULONGLONG& since = missing.emplace(d.text, GetTickCount64()).first->second;
    if (since != 0 && GetTickCount64() - since > 5000) {
        since = 0;
        SLOG("textdraws: sprite %s is not in this game, not drawn", d.text.c_str());
    }
}

void draw_one(ImDrawList* dl, safont::Queue& letters, const Def& d, float w, float h, uint32_t colour) {
    if (d.font == 4) {
        draw_sprite(dl, d, w, h, colour);
        return;
    }
    if (d.font == 5) {  // a model preview: samp.dll's picture of the model on its background, tinted like a sprite
        bool fx = false, fy = false;
        const safont::Rect r = sprite_rect(d, w, h, fx, fy);
        if (!(colour >> 24) || r.x1 - r.x0 < 0.5f || r.y1 - r.y0 < 0.5f) return;
        previews::Look look;
        look.model = d.model;
        std::copy(d.rot, d.rot + 3, look.rot);
        look.zoom = d.zoom;
        look.colour1 = d.colour1;
        look.colour2 = d.colour2;
        look.back = d.back_colour;
        const ImVec2 uv0(fx ? 1.0f : 0.0f, fy ? 1.0f : 0.0f), uv1(fx ? 0.0f : 1.0f, fy ? 0.0f : 1.0f);
        if (previews::draw(dl, look, ImVec2(r.x0, r.y0), ImVec2(r.x1, r.y1), uv0, uv1, colour)) return;
        // Not read yet, or no such model: the background alone, as samp.dll's cleared raster.
        uint32_t back = 0;
        for (int i = 0; i < 4; ++i)
            back |= (((d.back_colour >> (8 * i)) & 0xFF) * ((colour >> (8 * i)) & 0xFF) / 255) << (8 * i);
        if (back >> 24) dl->AddRectFilled(ImVec2(r.x0, r.y0), ImVec2(r.x1, r.y1), back);
        return;
    }
    if (d.font > 5) return;
    letters.text(dl, d.x * w / 640.0f, d.y * h / 448.0f, d.text, style_of(d, w, h, colour));
}

}  // namespace

void show(uint16_t id, const Def& def) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_shared[id] = def;
    ++g_shared_version;
}

void hide(uint16_t id) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_shared.erase(id)) ++g_shared_version;
}

void set_text(uint16_t id, const std::string& text) {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_shared.find(id);
    if (it == g_shared.end()) return;  // SA-MP keeps the text of hidden ones; the server sends it again to show them
    it->second.text = text;
    ++g_shared_version;
}

void game_text(int style, int ms, const std::string& text) {
    if (style < 0 || style >= kStyles) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    GameText& t = g_shared_texts[style];
    t.text = text;
    t.until = ms > 0 && !text.empty() ? GetTickCount64() + static_cast<ULONGLONG>(ms) : 0;
    ++g_shared_version;
}

void select(bool on, uint32_t hover_colour) {
    g_hover = hover_colour;
    const bool was = g_selecting.exchange(on);
    // SA-MP's client answers a cancel by the server with the cancel click too (OnPlayerClickTextDraw, 65535).
    if (was && !on) {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_clicks.push_back(kCancel);
    }
}

bool selecting() { return g_selecting; }

void take_clicks(std::vector<uint16_t>& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    out.insert(out.end(), g_clicks.begin(), g_clicks.end());
    g_clicks.clear();
}

void clear() {
    g_selecting = false;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_shared.clear();
    for (GameText& t : g_shared_texts) t = GameText();
    g_clicks.clear();
    ++g_shared_version;
}

bool handle_message(const MSG& msg) {
    const size_t key = msg.wParam & 0xFF;
    if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) {
        if (!g_swallowed.test(key)) return false;
        g_swallowed.reset(key);
        return true;
    }
    if (!g_selecting || msg.message != WM_KEYDOWN || key != VK_ESCAPE || !overlay::hud_visible()) return false;
    g_swallowed.set(key);
    g_selecting = false;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_clicks.push_back(kCancel);
    return true;
}

void before_frame() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_version == g_shared_version) return;
    g_version = g_shared_version;
    g_draws = g_shared;
    for (int i = 0; i < kStyles; ++i) g_texts[i] = g_shared_texts[i];
}

void draw(const overlay::Frame& f) {
    if (!safont::ready()) return;
    const float w = f.width, h = f.height;
    // What lies on top has the mouse.
    const bool selecting = g_selecting && !dialog::is_open() && !palette::is_open() && !chat::has_mouse();

    // SA-MP marks every one under the cursor; a click belongs to the last of them, the one on top.
    const ImVec2 cursor = ImGui::GetIO().MousePos;
    const auto under_cursor = [&](const Def& d) {
        return selecting && d.selectable && rect_of(d, w, h).contains(cursor.x, cursor.y);
    };
    if (selecting && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        int hit = -1;
        for (const auto& [id, d] : g_draws) {
            if (under_cursor(d)) hit = id;
        }
        if (hit >= 0) {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_clicks.push_back(static_cast<uint16_t>(hit));
        }
    }

    safont::Queue letters;
    for (const auto& [id, d] : g_draws) {
        draw_one(f.draw, letters, d, w, h, under_cursor(d) ? static_cast<uint32_t>(g_hover) : d.letter_colour);
    }
    const ULONGLONG now = GetTickCount64();
    for (int i = 0; i < kStyles; ++i) {
        const GameText& t = g_texts[i];
        if (t.until <= now || t.text.empty()) continue;
        const Def d = game_text_def(i, t.text);
        draw_one(f.draw, letters, d, w, h, d.letter_colour);
    }
    letters.flush(f.draw);
}

}  // namespace sampde::textdraws
