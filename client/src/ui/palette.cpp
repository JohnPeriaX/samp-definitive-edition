#include "ui/palette.h"

#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <bitset>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <cwctype>
#include <deque>
#include <iterator>
#include <mutex>
#include <utility>

#include "log.h"
#include "ui/overlay.h"
#include "ui/textfield.h"
#include "ui/theme.h"

namespace sampde::palette {
namespace {

constexpr double kOpenTime = 0.14, kCloseTime = 0.10;  // as the dialogs
constexpr ULONGLONG kPointerStaysMs = 250;
constexpr uint32_t kHues[] = {0xFF0000, 0xFFFF00, 0x00FF00, 0x00FFFF, 0x0000FF, 0xFF00FF, 0xFF0000};

struct Key {
    int code = 0;  // virtual key, or a UTF-16 unit when typed
    bool typed = false, repeat = false, ctrl = false, shift = false;
};

// Game thread -> render thread, guarded by g_mutex.
std::mutex g_mutex;
bool g_have_pending = false, g_close_pending = false;
uint32_t g_pending_rgb = 0;
std::string g_pending_title;
std::deque<Key> g_keys;
bool g_have_result = false;
Result g_result;
std::atomic<bool> g_open{false};
std::atomic<ULONGLONG> g_closed_at{0};

// Game thread only.
std::bitset<256> g_swallowed;

// Render thread only.
enum class State { Closed, Open, Closing };
enum class Drag { None, Shades, Hues, Text };
State g_state = State::Closed;
double g_since = 0;  // when the state began
std::string g_title;
uint32_t g_old = 0, g_rgb = 0;    // the colour it was opened with, and the one now
float g_h = 0, g_s = 0, g_v = 0;  // the one now as hue, saturation and brightness, 0..1
ui::TextField g_code(16);         // its code, RRGGBB; room for a pasted "{RRGGBB}"
bool g_fresh = true;              // the window wrote the code: the first key typed starts a new one
Drag g_drag = Drag::None;

bool hex_digit(wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'F'); }

uint32_t rgb_of(float h, float s, float v) {
    float r = 0, g = 0, b = 0;
    ImGui::ColorConvertHSVtoRGB(h, s, v, r, g, b);
    const auto byte = [](float x) { return static_cast<uint32_t>(std::lround(std::clamp(x, 0.0f, 1.0f) * 255)); };
    return byte(r) << 16 | byte(g) << 8 | byte(b);
}

void show_code() {
    wchar_t hex[8];
    swprintf_s(hex, L"%06X", g_rgb);
    g_code.set(hex);
    g_fresh = true;
}

// A colour from a ready one, the code or the one before. A grey has no hue and black no saturation: those stay
// where they were, so the strip does not jump.
void take(uint32_t rgb, bool write_code) {
    g_rgb = rgb & 0xFFFFFF;
    float h = 0, s = 0, v = 0;
    ImGui::ColorConvertRGBtoHSV(static_cast<float>((g_rgb >> 16) & 0xFF) / 255, static_cast<float>((g_rgb >> 8) & 0xFF) / 255,
                                static_cast<float>(g_rgb & 0xFF) / 255, h, s, v);
    if (v > 0 && s > 0) g_h = h;
    if (v > 0) g_s = s;
    g_v = v;
    if (write_code) show_code();
}

// The mouse in the square or on the strip.
void moved() {
    g_rgb = rgb_of(g_h, g_s, g_v);
    show_code();
}

// The code was edited: only six hex digits stay; six of them are a colour.
void typed() {
    std::wstring clean;
    for (const wchar_t c : g_code.text()) {
        const wchar_t up = static_cast<wchar_t>(std::towupper(static_cast<wint_t>(c)));
        if (hex_digit(up) && clean.size() < 6) clean += up;
    }
    if (clean != g_code.text()) g_code.set(clean);
    if (clean.size() == 6) take(static_cast<uint32_t>(std::wcstoul(clean.c_str(), nullptr, 16)), false);
}

const char* name_of(uint32_t rgb) {
    for (const Named& c : kReady) {
        if (c.rgb == rgb) return c.name;
    }
    return "свой цвет";
}

void respond(bool chosen, double now) {
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_result.chosen = chosen;
        g_result.rgb = chosen ? g_rgb : g_old;
        g_have_result = true;
        if (!g_have_pending) g_open = false;
    }
    SLOG("palette: %s %06X", chosen ? "chosen" : "back to", chosen ? g_rgb : g_old);
    if (!chosen) take(g_old, true);  // what was tried on goes back while the window fades
    g_closed_at = GetTickCount64();
    g_state = State::Closing;
    g_since = now;
    g_drag = Drag::None;
}

void take_key(const Key& k, double now) {
    if (!k.typed && (k.code == VK_RETURN || k.code == VK_ESCAPE)) {
        if (!k.repeat) respond(k.code == VK_RETURN, now);  // held since the last window: not meant for this one
        return;
    }
    if (k.typed) {
        const wchar_t c = static_cast<wchar_t>(std::towupper(static_cast<wint_t>(k.code)));
        if (!hex_digit(c)) return;
        if (g_fresh) g_code.clear();
        g_code.type(c);
    } else if (!g_code.key(k.code, k.ctrl, k.shift)) {
        return;
    }
    g_fresh = false;
    typed();
}

// What the game thread has asked for since the last frame.
void follow(const overlay::Frame& f) {
    std::deque<Key> keys;
    bool fresh = false, close = false;
    uint32_t rgb = 0;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        fresh = std::exchange(g_have_pending, false);
        close = std::exchange(g_close_pending, false);
        if (fresh) {
            rgb = g_pending_rgb;
            g_title = std::move(g_pending_title);
        }
        keys.swap(g_keys);
    }
    if (fresh) {
        g_since = g_state == State::Closed ? f.time : f.time - kOpenTime;
        g_state = State::Open;
        g_old = rgb;
        take(rgb, true);
        g_drag = Drag::None;
    } else if (close && g_state == State::Open) {
        take(g_old, true);
        g_state = State::Closing;
        g_since = f.time;
    }
    for (const Key& k : keys) {
        if (g_state != State::Open) break;
        take_key(k, f.time);
    }
}

bool inside(const ImVec2& p, const ImVec2& a, const ImVec2& b) { return p.x >= a.x && p.x < b.x && p.y >= a.y && p.y < b.y; }

float distance(const ImVec2& p, const ImVec2& c) { return std::hypot(p.x - c.x, p.y - c.y); }

// A round handle: a faint dark edge, a white ring, the colour inside.
void knob(ImDrawList* d, const ImVec2& c, float r, uint32_t rgb, float alpha, float s) {
    d->AddCircleFilled(c, r + std::max(1.0f, 1.5f * s), theme::fade(IM_COL32(0, 0, 0, 110), alpha), 40);
    d->AddCircleFilled(c, r, theme::fade(theme::kWhite, alpha), 40);
    d->AddCircleFilled(c, r - std::round(2.5f * s), theme::fade(theme::solid(rgb), alpha), 40);
}

// A colour to click: a ring around it when it is the one now, a fainter one under the mouse.
void chip(ImDrawList* d, const ImVec2& c, float r, uint32_t rgb, bool chosen, bool over, float alpha, float s) {
    const float ring = r + std::round(4 * s);
    if (chosen) d->AddCircle(c, ring, theme::fade(theme::kWhite, alpha * 0.9f), 40, std::max(1.5f, 2 * s));
    else if (over) d->AddCircle(c, ring, theme::fade(theme::kWhite, alpha * 0.35f), 40, std::max(1.0f, 1.5f * s));
    d->AddCircleFilled(c, r, theme::fade(theme::solid(rgb), alpha), 40);
    d->AddCircle(c, r, theme::fade(theme::kWhite, alpha * 0.14f), 40, std::max(1.0f, s));  // dark ones on the dark window
}

// As the buttons of the dialogs. main: the one Enter presses. True: clicked.
bool button(const overlay::Frame& f, const ImVec2& a, const ImVec2& b, const char* label, bool main, float alpha, bool live) {
    const float size = f.font.text->FontSize, radius = 6 * f.ui;
    const bool over = live && inside(ImGui::GetIO().MousePos, a, b);
    const bool down = over && ImGui::IsMouseDown(ImGuiMouseButton_Left);
    f.draw->AddRectFilled(a, b, theme::fade(main ? theme::accent() : theme::kWhite, main ? alpha : alpha * 0.10f), radius);
    if (over) f.draw->AddRectFilled(a, b, theme::fade(theme::kWhite, alpha * (down ? 0.04f : 0.10f)), radius);
    f.draw->AddText(f.font.text, size, ImVec2(std::round((a.x + b.x - theme::width(f.font.text, size, label)) / 2),
                                              theme::top_of(f.font.text, size, (a.y + b.y) / 2)),
                    theme::fade(main ? theme::on_accent() : theme::kWhite, alpha), label);
    return over && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
}

void draw_open(const overlay::Frame& f, float alpha, float lift, bool live) {
    const ImGuiIO& io = ImGui::GetIO();
    ImDrawList* d = f.draw;
    ImFont* font = f.font.text;
    const float s = f.ui, size = font->FontSize, hair = std::max(1.0f, std::round(s));
    auto tint = [alpha](ImU32 c, float a = 1.0f) { return theme::fade(c, alpha * a); };
    const ImU32 white = theme::kWhite;

    // From the top: title, the square of shades, the strip of hues, the code, the ready colours, the buttons.
    const float pad = std::round(28 * s), inner = std::round(440 * s), gap = std::round(18 * s);
    const float head = std::round(58 * s), above = std::round(20 * s), shades_h = std::round(220 * s);
    const float strip_row = std::round(36 * s), code_h = std::round(40 * s), ready_row = std::round(30 * s);
    const float foot = std::round(22 * s), button_h = std::round(42 * s), below = std::round(16 * s);
    const float h = head + above + shades_h + gap + strip_row + gap + code_h + gap + ready_row + foot + button_h + below;
    const ImVec2 a(std::round((f.width - inner) / 2 - pad), std::round((f.height - h) / 2 + lift));
    const ImVec2 b(a.x + inner + 2 * pad, a.y + h);
    const float x0 = a.x + pad, x1 = b.x - pad;

    const ImVec2 shades0(x0, a.y + head + above), shades1(x1, shades0.y + shades_h);
    const float strip_y = shades1.y + gap + strip_row / 2;
    const float handle = std::round(10 * s), bar = std::round(7 * s);  // the knob on the strip, half the strip's height
    const float hue0 = x0 + strip_row + std::round(18 * s) + bar, hue1 = x1 - bar;  // where hue 0 and hue 1 are
    const ImVec2 code0(x0, strip_y + strip_row / 2 + gap), code1(x0 + std::round(150 * s), code0.y + code_h);
    const float code_mid = (code0.y + code1.y) / 2;
    const float r = std::round(14 * s);  // of a colour to click
    const ImVec2 old_at(x1 - r, code_mid);
    const float ready_y = code1.y + gap + ready_row / 2;
    const float step = (inner - 2 * r) / static_cast<float>(std::size(kReady) - 1);
    auto ready_at = [&](size_t i) { return ImVec2(x0 + r + step * static_cast<float>(i), ready_y); };

    // The mouse first, so that everything is drawn where it is now.
    int hovered = -1, answer = -1;
    bool over_old = false;
    if (live) {
        const ImVec2 m = io.MousePos;
        const bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) g_drag = Drag::None;
        for (size_t i = 0; i < std::size(kReady); ++i) {
            if (distance(m, ready_at(i)) <= r + 4 * s) hovered = static_cast<int>(i);
        }
        over_old = distance(m, old_at) <= r + 4 * s;
        if (click) {
            if (inside(m, shades0, shades1)) {
                g_drag = Drag::Shades;
            } else if (m.x >= hue0 - handle && m.x <= hue1 + handle && std::fabs(m.y - strip_y) <= handle + 4 * s) {
                g_drag = Drag::Hues;
            } else if (hovered >= 0) {
                take(kReady[hovered].rgb, true);
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) answer = 1;
            } else if (over_old) {
                take(g_old, true);
            }
        }
        if (g_drag == Drag::Shades) {
            g_s = std::clamp((m.x - shades0.x) / (shades1.x - shades0.x), 0.0f, 1.0f);
            g_v = 1 - std::clamp((m.y - shades0.y) / (shades1.y - shades0.y), 0.0f, 1.0f);
            moved();
        } else if (g_drag == Drag::Hues) {
            g_h = std::clamp((m.x - hue0) / (hue1 - hue0), 0.0f, 1.0f);
            moved();
        }
    }
    theme::preview(static_cast<int>(g_rgb));  // the buttons of this window show it too

    theme::panel(d, a, b, 10 * s, s, alpha);
    ImFont* title = f.font.title;
    d->AddText(title, title->FontSize, ImVec2(x0, theme::top_of(title, title->FontSize, a.y + head / 2)), tint(white),
               g_title.c_str());
    d->AddRectFilled(ImVec2(a.x + hair, a.y + head), ImVec2(b.x - hair, a.y + head + hair), tint(white, 0.09f));

    // The square: from white to the pure hue across, to black downwards.
    const uint32_t pure = rgb_of(g_h, 1, 1);
    d->AddRectFilledMultiColor(shades0, shades1, tint(white), tint(theme::solid(pure)), tint(theme::solid(pure)), tint(white));
    d->AddRectFilledMultiColor(shades0, shades1, IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), tint(IM_COL32(0, 0, 0, 255)),
                               tint(IM_COL32(0, 0, 0, 255)));
    d->AddRect(shades0, shades1, tint(white, 0.10f), 0, 0, hair);
    knob(d, ImVec2(shades0.x + g_s * (shades1.x - shades0.x), shades0.y + (1 - g_v) * (shades1.y - shades0.y)),
         std::round(8 * s), g_rgb, alpha, s);

    // The colour now, and the strip of hues with round ends.
    const ImVec2 now_at(x0 + strip_row / 2, strip_y);
    d->AddCircleFilled(now_at, strip_row / 2, tint(theme::solid(g_rgb)), 48);
    d->AddCircle(now_at, strip_row / 2, tint(white, 0.16f), 48, hair);
    d->AddCircleFilled(ImVec2(hue0, strip_y), bar, tint(theme::solid(kHues[0])), 24);
    d->AddCircleFilled(ImVec2(hue1, strip_y), bar, tint(theme::solid(kHues[6])), 24);
    for (int i = 0; i < 6; ++i) {
        const float u0 = hue0 + (hue1 - hue0) * static_cast<float>(i) / 6, u1 = hue0 + (hue1 - hue0) * static_cast<float>(i + 1) / 6;
        const ImU32 c0 = tint(theme::solid(kHues[i])), c1 = tint(theme::solid(kHues[i + 1]));
        d->AddRectFilledMultiColor(ImVec2(u0, strip_y - bar), ImVec2(u1, strip_y + bar), c0, c1, c1, c0);
    }
    knob(d, ImVec2(hue0 + g_h * (hue1 - hue0), strip_y), handle, pure, alpha, s);

    // The code, the name of the colour, and the one it was.
    d->AddRectFilled(code0, code1, tint(IM_COL32(0, 0, 0, 120)), 6 * s);
    d->AddRect(code0, code1, tint(theme::accent_light()), 6 * s, 0, hair);
    const float hash_x = code0.x + std::round(12 * s);
    d->AddText(font, size, ImVec2(hash_x, theme::top_of(font, size, code_mid)), tint(theme::kGrey), "#");
    ui::TextField::Look look;
    look.font = font;
    look.size = size;
    look.colour = tint(white);
    look.selection = tint(theme::accent());
    look.caret = live ? tint(white) : 0;
    g_code.draw(d, ImVec2(hash_x + theme::width(font, size, "#") + std::round(4 * s), code0.y),
                ImVec2(code1.x - std::round(10 * s), code1.y), look, f.time);
    if (live) {
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && inside(io.MousePos, code0, code1)) {
            g_fresh = false;
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                g_code.key('A', true, false);
            } else {
                g_code.point(io.MousePos.x, look, false);
                g_drag = Drag::Text;
            }
        } else if (g_drag == Drag::Text) {
            g_code.point(io.MousePos.x, look, true);
        }
    }
    const char* name = hovered >= 0 ? kReady[hovered].name : name_of(g_rgb);
    d->AddText(font, size, ImVec2(code1.x + std::round(16 * s), theme::top_of(font, size, code_mid)), tint(theme::kGrey), name);
    const char* was = "было";
    d->AddText(font, size, ImVec2(old_at.x - r - std::round(10 * s) - theme::width(font, size, was), theme::top_of(font, size, code_mid)),
               tint(theme::kGrey), was);
    chip(d, old_at, r, g_old, false, over_old, alpha, s);

    for (size_t i = 0; i < std::size(kReady); ++i)
        chip(d, ready_at(i), r, kReady[i].rgb, kReady[i].rgb == g_rgb, static_cast<int>(i) == hovered, alpha, s);

    const float w = std::floor((x1 - x0 - std::round(10 * s)) / 2), y = b.y - below - button_h;
    if (button(f, ImVec2(x0, y), ImVec2(x0 + w, y + button_h), "Выбрать", true, alpha, live)) answer = 1;
    if (button(f, ImVec2(x1 - w, y), ImVec2(x1, y + button_h), "Назад", false, alpha, live)) answer = 0;
    if (live && answer >= 0) respond(answer == 1, f.time);
}

}  // namespace

void open(uint32_t rgb, const std::string& title) {
    SLOG("palette: open with %06X", rgb & 0xFFFFFF);
    std::lock_guard<std::mutex> lock(g_mutex);
    g_pending_rgb = rgb & 0xFFFFFF;
    g_pending_title = title;
    g_have_pending = true;
    g_close_pending = false;
    g_have_result = false;
    g_keys.clear();  // meant for the window before
    g_open = true;
}

void close() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_open) return;
    g_have_pending = false;
    g_close_pending = true;
    g_open = false;
    g_closed_at = GetTickCount64();
}

bool is_open() { return g_open; }

bool wants_pointer() { return g_open || GetTickCount64() - g_closed_at < kPointerStaysMs; }

bool take_result(Result& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_have_result) return false;
    g_have_result = false;
    out = g_result;
    return true;
}

bool handle_message(const MSG& msg) {
    const size_t key = msg.wParam & 0xFF;
    if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) {
        const bool hide = g_swallowed.test(key);
        g_swallowed.reset(key);
        return hide;
    }
    if (!g_open || !overlay::hud_visible() || (msg.message != WM_KEYDOWN && msg.message != WM_CHAR)) return false;
    Key k;
    k.typed = msg.message == WM_CHAR;
    k.code = static_cast<int>(k.typed ? msg.wParam & 0xFFFF : key);
    k.repeat = (msg.lParam & 0x40000000) != 0;
    k.ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;  // AltGr = Ctrl + Alt
    k.shift = GetKeyState(VK_SHIFT) < 0;
    if (!k.typed) {
        // A key held since before the window: the game has seen the press and needs the release.
        if (!k.repeat) g_swallowed.set(key);
        if (key != VK_RETURN && key != VK_ESCAPE) TranslateMessage(&msg);
    }
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_keys.size() < 512) g_keys.push_back(k);
    return true;
}

void draw(const overlay::Frame& f) {
    follow(f);
    if (g_state == State::Closed) return;
    const float t = static_cast<float>((f.time - g_since) / (g_state == State::Open ? kOpenTime : kCloseTime));
    if (g_state == State::Closing && t >= 1) {
        g_state = State::Closed;
        theme::preview(-1);
        return;
    }
    const float alpha = g_state == State::Open ? theme::ease(t) : 1 - t;
    draw_open(f, alpha, g_state == State::Open ? (1 - alpha) * 14 * f.ui : 0, g_state == State::Open);
}

}  // namespace sampde::palette
