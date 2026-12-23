#include "ui/classselect.h"

#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <bitset>
#include <cfloat>
#include <cmath>
#include <utility>

#include "lang.h"
#include "ui/chat.h"
#include "ui/dialog.h"
#include "ui/loading.h"
#include "ui/overlay.h"
#include "ui/theme.h"

namespace sampde::classselect {
namespace {

constexpr uint64_t kDeadHandMs = 2000;  // after a death the keys count only then
constexpr uint64_t kStepMs = 250;       // an arrow that is held goes on so often
constexpr uint64_t kClickMs = 250;
constexpr int kSoundNext = 1052, kSoundBefore = 1053;

enum Button { kBefore, kNext, kSpawn, kButtons };

// Game thread only.
bool g_on = false;
bool g_shown = false;     // the bar has come up and the first class was asked for
bool g_may_take = false;  // the server has answered for the class that is shown
bool g_waiting = false;   // for its answer to the spawn
bool g_ask_again = false;
int g_classes = 0, g_class = 0;
uint64_t g_since = 0, g_stepped_at = 0, g_clicked_at = 0;
std::bitset<kButtons> g_held, g_pressed;  // keys down, and those pressed since the last frame
std::bitset<256> g_swallowed;

std::atomic<bool> g_visible{false}, g_live{false};
std::atomic<uint32_t> g_clicks{0};  // render thread -> game thread, one bit for a button

float g_alpha = 0;  // render thread

int button_of(size_t key) {
    switch (key) {
    case VK_LEFT: return kBefore;
    case VK_RIGHT: return kNext;
    case VK_SHIFT: return kSpawn;
    default: return -1;
    }
}

void step(Button to, Asks& asks) {
    g_may_take = false;
    if (to == kNext) g_class = g_class + 1 >= g_classes ? 0 : g_class + 1;
    else g_class = std::max(0, (g_class == 0 ? g_classes : g_class) - 1);
    asks.cls = g_class;
    asks.sound = to == kNext ? kSoundNext : kSoundBefore;
}

void spawn(Asks& asks) {
    g_waiting = true;
    asks.spawn = true;
}

}  // namespace

void begin(int classes, bool died) {
    g_on = true;
    g_shown = g_may_take = g_waiting = false;
    g_classes = std::max(classes, 0);
    if (g_class >= g_classes) g_class = 0;  // after a death SA-MP goes on at the class it had
    g_since = died ? GetTickCount64() : 0;
    g_held.reset();
    g_pressed.reset();
    g_clicks = 0;
}

void end() {
    g_on = g_shown = false;
    g_visible = g_live = false;
}

bool on() { return g_on; }

void answer(bool may_take) { g_may_take = may_take; }

void refused() { g_waiting = false; }

Asks update(bool waits, bool hidden, uint64_t now) {
    Asks asks;
    const uint32_t clicks = g_clicks.exchange(0);
    const std::bitset<kButtons> pressed = g_pressed;
    g_pressed.reset();
    if (!g_on || hidden) {
        g_shown = false;
        g_visible = g_live = false;
        return asks;
    }
    g_live = !waits;
    if (waits) {
        g_held.reset();
        return asks;
    }
    if (!g_shown) {
        g_shown = true;
        g_visible = true;
        asks.cls = g_class;
        return asks;
    }
    if (clicks && now - g_clicked_at >= kClickMs) {
        g_clicked_at = now;
        if (clicks & 1u << kSpawn) spawn(asks);
        else step(clicks & 1u << kNext ? kNext : kBefore, asks);
        return asks;
    }
    if (g_waiting || (g_since && now - g_since < kDeadHandMs)) return asks;
    const std::bitset<kButtons> keys = g_held | pressed;
    if (keys.test(kSpawn)) {
        spawn(asks);
    } else if (g_may_take && (keys.test(kBefore) || keys.test(kNext)) && now - g_stepped_at > kStepMs) {
        g_stepped_at = now;
        step(keys.test(kBefore) ? kBefore : kNext, asks);
    }
    return asks;
}

bool wants_pointer() { return g_live && g_shown && loading::finished(); }

bool handle_message(const MSG& msg) {
    const size_t key = msg.wParam & 0xFF;
    const int button = button_of(key);
    if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) {
        if (button >= 0) g_held.reset(static_cast<size_t>(button));
        const bool hide = g_swallowed.test(key);
        g_swallowed.reset(key);
        return hide;
    }
    if (msg.message != WM_KEYDOWN || button < 0 || !wants_pointer() || !overlay::hud_visible() || chat::typing() ||
        dialog::is_open())
        return false;
    if (!(msg.lParam & 0x40000000)) g_pressed.set(static_cast<size_t>(button));
    g_held.set(static_cast<size_t>(button));
    g_swallowed.set(key);
    return true;
}

void ask_again() { g_ask_again = true; }

bool take_ask_again() { return std::exchange(g_ask_again, false); }

void draw(const overlay::Frame& f) {
    g_alpha = theme::glide(g_alpha * 255, g_visible ? 255.0f : 0.0f, 20.0f, f.dt) / 255;
    if (g_alpha <= 0) return;
    // SA-MP's bar is 310 x 40 with its lower edge 50 pixels above that of the window, the buttons 90 x 30.
    const float s = f.ui, pad = std::round(8 * s), gap = std::round(8 * s);
    ImFont* const font = f.font.chat;
    const char* const words = lang::tr(lang::Id::class_spawn);
    const float wide = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0, words).x + 32 * s;
    const float w = std::round(std::max(104 * s, wide)), h = std::round(40 * s);
    const float all = 2 * pad + static_cast<float>(kButtons) * w + static_cast<float>(kButtons - 1) * gap;
    const ImVec2 a(std::round((f.width - all) / 2), std::round(f.height - 50 * s - h - 2 * pad));
    theme::panel(f.draw, a, ImVec2(a.x + all, a.y + h + 2 * pad), 12 * s, s, g_alpha);
    theme::ButtonLook look;
    look.font = font;
    look.radius = 6 * s;
    look.alpha = g_alpha;
    look.live = g_live && g_visible;
    for (int i = 0; i < kButtons; ++i) {
        const ImVec2 p(a.x + pad + static_cast<float>(i) * (w + gap), a.y + pad);
        look.main = i == kSpawn;
        const char* label = i == kBefore ? "<<" : i == kNext ? ">>" : words;
        if (theme::button(f.draw, p, ImVec2(p.x + w, p.y + h), label, look)) g_clicks |= 1u << i;
    }
}

}  // namespace sampde::classselect
