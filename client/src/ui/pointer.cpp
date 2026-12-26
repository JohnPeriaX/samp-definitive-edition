#include "ui/pointer.h"

#include <imgui.h>

#include <atomic>
#include <bitset>
#include <cfloat>
#include <deque>
#include <mutex>

#include "debuglog.h"
#include "hooks.h"
#include "log.h"

namespace sampde::pointer {
namespace {

constexpr int kButtons = 5;  // left, right, middle and the two at the side

using SetCursorPosFn = BOOL(WINAPI*)(int, int);
using GetCursorPosFn = BOOL(WINAPI*)(LPPOINT);
using ClipCursorFn = BOOL(WINAPI*)(const RECT*);
using SetCursorFn = HCURSOR(WINAPI*)(HCURSOR);
using ShowCursorFn = int(WINAPI*)(BOOL);
SetCursorPosFn o_set_cursor_pos = &SetCursorPos;
GetCursorPosFn o_get_cursor_pos = &GetCursorPos;
ClipCursorFn o_clip_cursor = &ClipCursor;
SetCursorFn o_set_cursor = &SetCursor;
ShowCursorFn o_show_cursor = &ShowCursor;

std::atomic<bool> g_ours{false};
std::atomic<HWND> g_window{nullptr};

// What the game believes: where it has put the cursor and what it has locked it into. Game thread only.
POINT g_game_position = {};
RECT g_game_clip = {};
bool g_game_clipped = false;
HCURSOR g_game_cursor = nullptr;  // the one it wants shown, and the count of ShowCursor it has reached
int g_game_shows = 0;
bool g_arrow = false;             // the calls that show it are hooked
std::bitset<kButtons> g_swallowed;  // pressed on our UI, so the game must not see the release either
std::atomic<bool> g_grabbed{false};  // see grab()
POINT g_held_at = {};

struct Event {
    enum Kind : uint8_t { kMove, kButton, kWheel } kind = kMove;
    int button = 0;
    bool down = false;
    float x = 0, y = 0;           // kMove: the place in the window's client area; kWheel: y = notches
    float width = 0, height = 0;  // the size of that area, 0 = the same as the picture
};
std::mutex g_mutex;
std::deque<Event> g_events;  // under g_mutex: game thread -> render thread

void push(const Event& e) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_events.size() < 512) g_events.push_back(e);
}

void push_move(const MSG& msg) {
    Event e;
    e.x = static_cast<float>(static_cast<short>(LOWORD(msg.lParam)));
    e.y = static_cast<float>(static_cast<short>(HIWORD(msg.lParam)));
    RECT client;
    if (msg.hwnd && GetClientRect(msg.hwnd, &client)) {
        e.width = static_cast<float>(client.right);
        e.height = static_cast<float>(client.bottom);
    }
    push(e);
}

void push_button(int button, bool down) {
    Event e;
    e.kind = Event::kButton;
    e.button = button;
    e.down = down;
    push(e);
}

BOOL WINAPI hk_set_cursor_pos(int x, int y) {
    if (!g_ours) return o_set_cursor_pos(x, y);
    g_game_position = {x, y};
    return TRUE;
}

BOOL WINAPI hk_get_cursor_pos(LPPOINT at) {
    if (!g_ours || !at) return o_get_cursor_pos(at);
    *at = g_game_position;
    return TRUE;
}

BOOL WINAPI hk_clip_cursor(const RECT* area) {
    g_game_clipped = area != nullptr;
    if (area) g_game_clip = *area;
    return g_ours ? TRUE : o_clip_cursor(area);
}

HCURSOR arrow() {
    static const HCURSOR cursor = LoadCursorW(nullptr, IDC_ARROW);
    return cursor;
}

// The game sets its cursor with every move of the mouse: none, while it plays.
HCURSOR WINAPI hk_set_cursor(HCURSOR cursor) {
    if (!g_ours) return o_set_cursor(cursor);
    const HCURSOR before = g_game_cursor;
    g_game_cursor = cursor;
    o_set_cursor(arrow());
    return before;
}

int WINAPI hk_show_cursor(BOOL show) {
    if (!g_ours) return o_show_cursor(show);
    return g_game_shows += show ? 1 : -1;
}

// Dialogs get the cursor of Windows, as in SA-MP: one we draw ourselves comes some frames after the hand.
void show_arrow() {
    g_game_cursor = GetCursor();
    int shows = o_show_cursor(TRUE);
    g_game_shows = shows - 1;
    while (shows < 0) shows = o_show_cursor(TRUE);
    o_set_cursor(arrow());
}

void hide_arrow() {
    int shows = o_show_cursor(FALSE);
    while (shows > g_game_shows) shows = o_show_cursor(FALSE);
    while (shows < g_game_shows) shows = o_show_cursor(TRUE);
    o_set_cursor(g_game_cursor);
}

// The cursor of Windows in a picture of this size. False: there is no window yet, or the cursor is outside of it.
bool locate(float width, float height, float& x, float& y) {
    const HWND window = g_window;
    POINT at;
    RECT client;
    if (!window || !o_get_cursor_pos(&at) || !ScreenToClient(window, &at) || !GetClientRect(window, &client) ||
        client.right <= 0 || client.bottom <= 0)
        return false;
    x = static_cast<float>(at.x) * width / static_cast<float>(client.right);
    y = static_cast<float>(at.y) * height / static_cast<float>(client.bottom);
    return PtInRect(&client, at) != FALSE;
}

// When it cannot be shown we draw one.
bool system_cursor_visible() {
    CURSORINFO info = {};
    info.cbSize = sizeof(info);
    return GetCursorInfo(&info) && (info.flags & CURSOR_SHOWING) && info.hCursor;
}

int button_of(const MSG& msg) {
    switch (msg.message) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_LBUTTONUP: return 0;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
    case WM_RBUTTONUP: return 1;
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
    case WM_MBUTTONUP: return 2;
    case WM_XBUTTONDOWN:
    case WM_XBUTTONDBLCLK:
    case WM_XBUTTONUP: return GET_XBUTTON_WPARAM(msg.wParam) == XBUTTON2 ? 4 : 3;
    default: return -1;
    }
}

}  // namespace

bool install(HMODULE exe) {
    const bool ok = hooks::patch_iat(exe, "USER32.dll", "SetCursorPos", reinterpret_cast<void*>(&hk_set_cursor_pos),
                                     reinterpret_cast<void**>(&o_set_cursor_pos)) &&
                    hooks::patch_iat(exe, "USER32.dll", "GetCursorPos", reinterpret_cast<void*>(&hk_get_cursor_pos),
                                     reinterpret_cast<void**>(&o_get_cursor_pos)) &&
                    hooks::patch_iat(exe, "USER32.dll", "ClipCursor", reinterpret_cast<void*>(&hk_clip_cursor),
                                     reinterpret_cast<void**>(&o_clip_cursor));
    g_arrow = ok &&
              hooks::patch_iat(exe, "USER32.dll", "SetCursor", reinterpret_cast<void*>(&hk_set_cursor),
                               reinterpret_cast<void**>(&o_set_cursor)) &&
              hooks::patch_iat(exe, "USER32.dll", "ShowCursor", reinterpret_cast<void*>(&hk_show_cursor),
                               reinterpret_cast<void**>(&o_show_cursor));
    SLOG("pointer: the game's cursor calls %s", ok ? "hooked" : "not found, the mouse will not work in dialogs");
    return ok;
}

void set_window(HWND window) { g_window = window; }

void take(bool on) {
    if (on == g_ours) return;
    const HWND window = g_window;
    const bool in_front = window && GetForegroundWindow() == window;
    DLOG("pointer: %s%s", on ? "our UI has the mouse" : "the game has the mouse again",
         in_front ? "" : ", the window is not in front");
    if (on) {
        o_get_cursor_pos(&g_game_position);
        g_ours = true;
        if (in_front) o_clip_cursor(nullptr);
        if (g_arrow) show_arrow();
        return;
    }
    g_ours = false;
    if (g_arrow) hide_arrow();
    for (int b = 0; b < kButtons; ++b) push_button(b, false);
    if (!in_front) return;
    // Back to where the game believes it is, or the next move would turn the camera by the whole way.
    if (g_game_clipped) o_clip_cursor(&g_game_clip);
    o_set_cursor_pos(g_game_position.x, g_game_position.y);
}

void grab() {
    if (g_grabbed || !g_ours || !o_get_cursor_pos(&g_held_at)) return;
    g_grabbed = true;
    if (g_arrow) o_set_cursor(nullptr);
}

bool way(float& dx, float& dy) {
    const HWND window = g_window;
    POINT at;
    if (!g_grabbed || !g_ours || !window || GetForegroundWindow() != window || !o_get_cursor_pos(&at)) return false;
    dx = static_cast<float>(at.x - g_held_at.x);
    dy = static_cast<float>(at.y - g_held_at.y);
    if (dx != 0 || dy != 0) o_set_cursor_pos(g_held_at.x, g_held_at.y);
    return true;
}

void let_go(float x, float y) {
    if (!g_grabbed.exchange(false) || !g_ours) return;
    if (g_arrow) o_set_cursor(arrow());
    const HWND window = g_window;
    RECT client;
    POINT at = {static_cast<LONG>(x), static_cast<LONG>(y)};
    if (window && GetForegroundWindow() == window && GetClientRect(window, &client) && PtInRect(&client, at) && ClientToScreen(window, &at))
        o_set_cursor_pos(at.x, at.y);
}

bool handle_message(const MSG& msg) {
    switch (msg.message) {
    case WM_LBUTTONUP:
    case WM_RBUTTONUP:
    case WM_MBUTTONUP:
    case WM_XBUTTONUP: {
        const int button = button_of(msg);
        if (g_ours) {
            push_move(msg);
            push_button(button, false);
        }
        const bool hide = g_swallowed.test(static_cast<size_t>(button));
        g_swallowed.reset(static_cast<size_t>(button));
        return hide;  // a press the game has seen needs its release
    }
    default: break;
    }
    if (!g_ours) return false;
    switch (msg.message) {
    case WM_MOUSEMOVE:
        push_move(msg);
        return true;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONDBLCLK:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONDBLCLK:
    case WM_XBUTTONDOWN:
    case WM_XBUTTONDBLCLK: {
        const int button = button_of(msg);
        push_move(msg);
        push_button(button, true);
        g_swallowed.set(static_cast<size_t>(button));
        return true;
    }
    case WM_MOUSEWHEEL: {
        Event e;
        e.kind = Event::kWheel;
        e.y = static_cast<float>(GET_WHEEL_DELTA_WPARAM(msg.wParam)) / WHEEL_DELTA;
        push(e);
        return true;
    }
    case WM_INPUT: {
        RAWINPUTHEADER head = {};
        UINT size = sizeof(head);
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(msg.lParam), RID_HEADER, &head, &size, sizeof(head)) ==
                static_cast<UINT>(-1) ||
            head.dwType != RIM_TYPEMOUSE)
            return false;
        DefWindowProcW(msg.hwnd, msg.message, msg.wParam, msg.lParam);  // frees the input
        return true;
    }
    default: return false;
    }
}

void before_frame(float width, float height) {
    std::deque<Event> events;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        events.swap(g_events);
    }
    ImGuiIO& io = ImGui::GetIO();
    for (const Event& e : events) {
        switch (e.kind) {
        case Event::kMove:
            io.AddMousePosEvent(e.width > 0 ? e.x * width / e.width : e.x, e.height > 0 ? e.y * height / e.height : e.y);
            break;
        case Event::kButton: io.AddMouseButtonEvent(e.button, e.down); break;
        case Event::kWheel: io.AddMouseWheelEvent(0, e.y); break;
        }
    }
    if (!g_ours) {
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        io.MouseDrawCursor = false;
        return;
    }
    bool inside = true;
    if (g_window) {
        float x = 0, y = 0;
        inside = locate(width, height, x, y);
        io.AddMousePosEvent(inside ? x : -FLT_MAX, inside ? y : -FLT_MAX);
    }
    io.MouseDrawCursor = inside && !g_grabbed && !system_cursor_visible();
}

}  // namespace sampde::pointer
