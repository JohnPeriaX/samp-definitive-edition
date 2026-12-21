#include "ui/chat.h"

#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <bitset>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>

#include "game/bridge.h"
#include "log.h"
#include "settings.h"
#include "ui/dialog.h"
#include "ui/keyboard.h"
#include "ui/loading.h"
#include "ui/netstats.h"
#include "ui/overlay.h"
#include "ui/text.h"
#include "ui/textfield.h"
#include "ui/theme.h"

namespace sampde::chat {
namespace {

constexpr int kMaxChars = 160;      // per line of script text
constexpr size_t kMaxInput = 128;   // SA-MP's limit for chat and commands
constexpr size_t kMaxHistory = 20;
constexpr size_t kMaxLines = 200;

struct Line {
    text::Rich segments;
    uint32_t rgb = 0xFFFFFF;           // colour of the whole line, for the script text
    wchar_t plain[kMaxChars] = {};     // without colour codes, for the script text
    double shown_at = 0;               // render thread: it fades in
    std::string time;                  // when it came, for /timestamp
};

std::mutex g_mutex;  // guards everything below: game thread writes, render thread draws
std::deque<Line> g_lines;
bool g_typing = false;
ui::TextField g_input(kMaxInput);
float g_input_alpha = 0;
float g_lines_alpha = 255;
int g_back = 0;  // how many lines the view is behind the newest one
std::vector<std::wstring> g_history;
size_t g_history_at = 0;
std::vector<std::string> g_typed;

// Game thread only.
std::bitset<256> g_swallowed;  // keys whose press the game did not see: hide the release too
size_t g_opening = 0;          // the key that opened the input, while it is down

int lines_shown() { return settings::get(settings::Key::ChatLines); }

// --- input line (g_mutex held) ---

// What was typed when the input was closed without sending is still there, as in SA-MP.
void open_input() {
    g_typing = true;
    g_history_at = g_history.size();
}

// Line 0 to 9 of the newest ten, null when there are not so many yet.
const Line* newest(size_t index) {
    index += g_lines.size() > kLines ? g_lines.size() - kLines : 0;
    return index < g_lines.size() ? &g_lines[index] : nullptr;
}

void recall(int step) {
    if (g_history.empty()) return;
    const auto at = static_cast<std::ptrdiff_t>(g_history_at) + step;
    if (at < 0) return;
    g_history_at = std::min(static_cast<size_t>(at), g_history.size());
    g_input.set(g_history_at < g_history.size() ? g_history[g_history_at] : std::wstring());
}

void submit() {
    g_typing = false;
    g_back = 0;
    const std::wstring typed = g_input.text();
    g_input.clear();
    if (typed.find_first_not_of(L' ') == std::wstring::npos) return;
    if (g_history.empty() || g_history.back() != typed) g_history.push_back(typed);
    if (g_history.size() > kMaxHistory) g_history.erase(g_history.begin());
    g_typed.push_back(text::to_server(text::utf8(typed)));
}

// PageUp and PageDown look through the lines that have gone by.
bool page_key(size_t key) {
    if (key != VK_PRIOR && key != VK_NEXT) return false;
    const int page = lines_shown(), most = std::max(0, static_cast<int>(g_lines.size()) - page);
    g_back = std::clamp(g_back + (key == VK_PRIOR ? page - 1 : 1 - page), 0, most);
    return true;
}

// A key pressed while typing. Characters come as WM_CHAR after TranslateMessage.
void edit_key(const MSG& msg) {
    const bool ctrl = GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0;  // AltGr = Ctrl + Alt
    switch (msg.wParam) {
    case VK_RETURN: submit(); break;
    case VK_ESCAPE:
    case VK_F6: g_typing = false; break;
    case VK_UP: recall(-1); break;
    case VK_DOWN: recall(1); break;
    default:
        if (page_key(msg.wParam)) break;
        if (!g_input.key(static_cast<int>(msg.wParam), ctrl, GetKeyState(VK_SHIFT) < 0) && !ctrl) TranslateMessage(&msg);
        break;
    }
}

}  // namespace

void add(uint32_t rgb, const char* message) {
    Line line;
    line.rgb = rgb & 0xFFFFFF;
    line.segments = text::parse(message, line.rgb);
    std::string plain = text::strip_codes(message);
    for (char& c : plain) {
        if (c == '~' || static_cast<unsigned char>(c) < 32) c = ' ';  // '~' is markup for the game's text renderer
    }
    SLOG("chat: %s", text::utf8_from_server(plain).c_str());
    wcsncpy_s(line.plain, text::widen_server(plain).c_str(), _TRUNCATE);
    SYSTEMTIME now;
    GetLocalTime(&now);
    char time[16];
    snprintf(time, sizeof(time), "[%02d:%02d:%02d] ", now.wHour, now.wMinute, now.wSecond);
    line.time = time;

    std::lock_guard<std::mutex> lock(g_mutex);
    g_lines.push_back(std::move(line));
    if (g_lines.size() > kMaxLines) g_lines.pop_front();
    if (g_back > 0) g_back = std::clamp(g_back + 1, 0, std::max(0, static_cast<int>(g_lines.size()) - lines_shown()));  // the view stays
}

void add_debug(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    add(kDebugColour, buf);
}

void say(const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    add(kDebugColour, text::to_server(buf).c_str());
}

void submit(const std::string& text) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_typed.push_back(text);
}

void open() {
    std::lock_guard<std::mutex> lock(g_mutex);
    open_input();
}

void take_typed(std::vector<std::string>& out) {
    std::lock_guard<std::mutex> lock(g_mutex);
    out.swap(g_typed);
    g_typed.clear();
}

bool typing() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_typing;
}

bool handle_message(const MSG& msg) {
    const size_t key = msg.wParam & 0xFF;
    if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) {
        const bool hide = g_swallowed.test(key);
        g_swallowed.reset(key);
        if (key == g_opening) g_opening = 0;
        return hide;
    }
    if (msg.message != WM_KEYDOWN && msg.message != WM_CHAR) return false;

    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_typing && (!overlay::hud_visible() || dialog::is_open())) g_typing = false;
    if (msg.message == WM_CHAR) {
        if (!g_typing) return false;
        g_input.type(static_cast<wchar_t>(msg.wParam));
        return true;
    }
    const bool repeat = (msg.lParam & 0x40000000) != 0;
    if (g_typing) {
        // The key that opened the input is still down: it neither types nor closes it.
        if (!(repeat && (key == g_opening || key == VK_F6))) edit_key(msg);
        g_swallowed.set(key);
        return true;
    }
    if (overlay::active() && overlay::hud_visible() && loading::finished() && page_key(key)) {
        g_swallowed.set(key);
        return true;
    }
    if (repeat && g_swallowed.test(key)) return true;  // e.g. Enter held after sending
    if (!repeat && (key == 'T' || key == VK_F6) && overlay::hud_visible() && !dialog::is_open() && overlay::active() &&
        loading::finished()) {
        open_input();
        g_opening = key;
        g_swallowed.set(key);
        return true;
    }
    g_swallowed.reset(key);  // the game sees this press, so it must see the release
    return false;
}

void draw(const overlay::Frame& f) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (netstats::visible() && !g_typing) return;  // F5 held: the figures of the network in its place, as in SA-MP
    ImFont* font = f.font.chat;
    const float s = f.ui, size = font->FontSize, step = std::round(size * 1.12f);
    const size_t lines = static_cast<size_t>(lines_shown());
    const bool with_time = settings::get(settings::Key::Timestamp) != 0;
    const int opacity = g_typing ? 100 : settings::get(settings::Key::ChatOpacity);
    g_lines_alpha = theme::glide(g_lines_alpha, 2.55f * static_cast<float>(opacity), 18.0f, f.dt);
    const float all_alpha = g_lines_alpha / 255;
    const float left = std::round(12 * s), top = std::round(10 * s), edge = std::max(1.0f, std::round(s));

    // The newest lines that fit, long ones broken.
    struct Shown {
        text::Rich text;
        float alpha;
    };
    std::vector<Shown> shown;
    const size_t end = g_lines.size() - std::min(g_lines.size(), static_cast<size_t>(g_back));
    for (size_t i = end; i-- > 0 && shown.size() < lines;) {
        Line& line = g_lines[i];
        if (line.shown_at == 0) line.shown_at = f.time;
        const float alpha = theme::ease(static_cast<float>((f.time - line.shown_at) / 0.18));
        text::Rich whole;
        if (with_time) whole.push_back({0xFFFFFF, line.time});
        whole.insert(whole.end(), line.segments.begin(), line.segments.end());
        std::vector<text::Rich> parts = text::wrap(font, size, whole, f.width - 2 * left);
        for (size_t p = parts.size(); p-- > 0 && shown.size() < lines;) shown.push_back({std::move(parts[p]), alpha * all_alpha});
    }
    float y = top;
    for (size_t i = shown.size(); i-- > 0; y += step)
        text::draw(f.draw, font, size, ImVec2(left, y), shown[i].text, {edge, shown[i].alpha});
    if (g_back > 0) {  // not at the newest line
        const float h = step * static_cast<float>(lines), all = static_cast<float>(g_lines.size()), x = std::round(4 * s);
        const float from = top + h * static_cast<float>(end - std::min(end, lines)) / all;
        f.draw->AddRectFilled(ImVec2(x, top), ImVec2(x + 3 * s, top + h), IM_COL32(0, 0, 0, 130));
        f.draw->AddRectFilled(ImVec2(x, from), ImVec2(x + 3 * s, from + h * static_cast<float>(lines) / all), theme::kWhite);
    }

    g_input_alpha = theme::glide(g_input_alpha * 255, g_typing ? 255.0f : 0.0f, 26.0f, f.dt) / 255;
    if (g_input_alpha <= 0) return;
    const float pad = std::round(12 * s);
    const ImVec2 a(left, std::round(top + step * static_cast<float>(lines) + 8 * s));
    const ImVec2 b(a.x + std::round(std::min(620 * s, f.width - 2 * left)), a.y + std::round(size + 20 * s));
    theme::panel(f.draw, a, b, 6 * s, s, g_input_alpha);
    ui::TextField::Look look;
    look.font = font;
    look.size = size;
    look.colour = theme::fade(theme::kWhite, g_input_alpha);
    look.selection = theme::fade(theme::accent(), g_input_alpha);
    look.caret = g_typing ? theme::kWhite : 0;
    // At the end of the line what the keys type now: the layout, and Caps Lock in words.
    const bool caps = keyboard::caps();
    const std::string mark = keyboard::layout() + (caps ? "  CAPS ВКЛ" : "  Caps выкл");
    const float small = std::round(0.78f * size), mark_x = std::round(b.x - pad - theme::width(font, small, mark));
    f.draw->AddText(font, small, ImVec2(mark_x, theme::top_of(font, small, (a.y + b.y) / 2)),
                    theme::fade(caps ? theme::accent_light() : theme::kGrey, g_input_alpha), mark.c_str());
    g_input.draw(f.draw, ImVec2(a.x + pad, a.y), ImVec2(mark_x - pad, b.y), look, f.time);
}

const wchar_t* text_for_key(const char* key) {
    if (strncmp(key, "SAMPC", 5) != 0 || key[5] < '0' || key[5] > '9' || key[6] != '\0') return nullptr;
    if (overlay::active()) return L"";  // the overlay draws the chat itself
    static wchar_t shown[kLines][kMaxChars];
    const size_t index = static_cast<size_t>(key[5] - '0');
    std::lock_guard<std::mutex> lock(g_mutex);
    const Line* line = newest(index);
    wcscpy_s(shown[index], line ? line->plain : L"");
    return shown[index];
}

void sync_colours() {
    if (overlay::active()) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    for (int i = 0; i < kLines; ++i) {
        const Line* line = newest(static_cast<size_t>(i));
        const uint32_t rgb = line ? line->rgb : 0xFFFFFF;
        bridge::set(bridge::kColourBase + 3 * i + 0, static_cast<int32_t>((rgb >> 16) & 0xFF));
        bridge::set(bridge::kColourBase + 3 * i + 1, static_cast<int32_t>((rgb >> 8) & 0xFF));
        bridge::set(bridge::kColourBase + 3 * i + 2, static_cast<int32_t>(rgb & 0xFF));
    }
}

}  // namespace sampde::chat
