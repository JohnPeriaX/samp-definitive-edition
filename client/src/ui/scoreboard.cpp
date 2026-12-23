#include "ui/scoreboard.h"

#include <imgui.h>

#include <algorithm>
#include <atomic>
#include <bitset>
#include <cmath>
#include <mutex>
#include <utility>

#include "lang.h"
#include "ui/chat.h"
#include "ui/dialog.h"
#include "ui/palette.h"
#include "ui/loading.h"
#include "ui/overlay.h"
#include "ui/text.h"
#include "ui/textfield.h"
#include "ui/theme.h"

namespace sampde::scoreboard {
namespace {

using lang::Id;
using lang::tr;

constexpr ULONGLONG kTapMs = 250;  // a longer press of TAB is the game's

struct Shown {
    int id = 0;
    std::string number, name, score, ping;  // UTF-8
    std::string search;                     // the name in small letters
    uint32_t rgb = 0xFFFFFF;
    bool me = false;
};

std::atomic<bool> g_open{false};
std::mutex g_mutex;  // guards all until the next comment
std::string g_server;
std::vector<Shown> g_rows;
std::vector<int> g_clicks;
Bar g_bar;
ui::TextField g_query(24);
int g_steps = 0;       // of the arrow keys, not made yet
bool g_enter = false;

// Game thread only.
std::bitset<256> g_swallowed;
ULONGLONG g_tab_at = 0;

std::string small(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    }
    return s;
}

// Names come with rows of spaces that would only take the room.
std::string one_spaced(const std::string& s) {
    std::string out;
    for (const char c : s) {
        if (c != ' ' || (!out.empty() && out.back() != ' ')) out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// The letter on a key, the same in every keyboard layout: names are Latin. 0: none.
wchar_t letter_of(size_t key, bool shift) {
    if (key >= 'A' && key <= 'Z') return static_cast<wchar_t>(shift ? key : key + 32);
    if (key >= '0' && key <= '9') return static_cast<wchar_t>(key);
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) return static_cast<wchar_t>('0' + (key - VK_NUMPAD0));
    switch (key) {
    case VK_SPACE:
    case VK_OEM_MINUS: return L'_';
    case VK_OEM_PERIOD: return L'.';
    case VK_OEM_4: return L'[';
    case VK_OEM_6: return L']';
    default: return 0;
    }
}

// A key for the search. False: not one of its keys.
bool search_key(size_t key) {
    const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0, shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    std::lock_guard<std::mutex> lock(g_mutex);
    switch (key) {
    case VK_UP: --g_steps; return true;
    case VK_DOWN: ++g_steps; return true;
    case VK_RETURN: g_enter = true; return true;
    default: break;
    }
    if (g_query.key(static_cast<int>(key), ctrl, shift)) return true;
    const wchar_t letter = ctrl ? L'\0' : letter_of(key, shift);
    if (letter) g_query.type(letter);
    return letter != 0;
}

bool clear_search() {
    std::lock_guard<std::mutex> lock(g_mutex);
    const bool had = !g_query.empty();
    g_query.clear();
    return had;
}

// How well a player fits what is searched for: 0 best, -1 not at all.
int fit(const Shown& r, const std::string& wanted) {
    if (r.number == wanted) return 0;
    const size_t at = r.search.find(wanted);
    if (at == 0) return 1;
    if (r.number.rfind(wanted, 0) == 0) return 2;
    return at != std::string::npos ? 3 : -1;
}

}  // namespace

void open() {
    if (g_open || dialog::is_open() || palette::is_open()) return;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_query.clear();
        g_steps = 0;
        g_enter = false;
    }
    g_open = true;
}

void close() { g_open = false; }

bool is_open() { return g_open; }

void publish(const std::string& server, std::vector<Row> rows) {
    // We come first, the others by their numbers.
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.me != b.me ? a.me : a.id < b.id; });
    std::vector<Shown> shown;
    shown.reserve(rows.size());
    for (const Row& r : rows) {
        shown.push_back({r.id, std::to_string(r.id), text::utf8_from_server(r.name), std::to_string(r.score),
                         std::to_string(r.ping), small(r.name), r.rgb, r.me});
    }
    std::string name = one_spaced(text::utf8_from_server(server));
    std::lock_guard<std::mutex> lock(g_mutex);
    g_server = std::move(name);
    g_rows.swap(shown);
}

Bar bar() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_bar;
}

void take_clicks(std::vector<int>& ids) {
    std::lock_guard<std::mutex> lock(g_mutex);
    ids.swap(g_clicks);
    g_clicks.clear();
}

bool handle_message(const MSG& msg) {
    const size_t key = msg.wParam & 0xFF;
    if (msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP) {
        if (g_swallowed.test(key)) {
            g_swallowed.reset(key);
            return true;
        }
        if (key == VK_TAB && g_tab_at && std::exchange(g_tab_at, 0) + kTapMs >= GetTickCount64()) open();
        return false;
    }
    if (msg.message != WM_KEYDOWN) return false;
    const bool again = (msg.lParam & 0x40000000) != 0;
    if (g_open && (key == VK_TAB || key == VK_ESCAPE)) {
        if (!again && !(key == VK_ESCAPE && clear_search())) close();
        g_swallowed.set(key);
        return true;
    }
    if (g_open && again && !g_swallowed.test(key)) return false;  // held since before: one goes on running, as in SA-MP
    if (g_open && search_key(key)) {
        g_swallowed.set(key);
        return true;
    }
    if (key == VK_TAB && !again) {
        const bool can = overlay::active() && overlay::hud_visible() && loading::finished() && !chat::typing() &&
                         !dialog::is_open();
        g_tab_at = can ? GetTickCount64() : 0;
    }
    return false;
}

void draw(const overlay::Frame& f) {
    static float alpha = 0, scroll = 0, scroll_to = 0;
    static int chosen = -1;
    if (g_open && dialog::is_open()) g_open = false;  // the server wants an answer first
    const bool live = g_open;
    if (live && alpha <= 0) {
        scroll = scroll_to = 0;
        chosen = -1;
    }
    alpha = theme::glide(alpha, live ? 255.0f : 0.0f, 26.0f, f.dt);
    if (alpha <= 0) return;
    const float shown = alpha / 255;

    std::lock_guard<std::mutex> lock(g_mutex);
    const ImGuiIO& io = ImGui::GetIO();
    const float s = f.ui, size = f.font.text->FontSize, hair = std::max(1.0f, std::round(s));
    const float pad = std::round(28 * s), side = std::round(12 * s), row_h = std::round(32 * s);
    const float head = std::round(58 * s), field_h = std::round(34 * s), field_gap = std::round(12 * s);
    const float columns_h = std::round(38 * s), top_h = head + field_gap + field_h + columns_h;

    // The players that fit the search, the best first. The window keeps its size meanwhile.
    const std::string wanted = small(text::utf8(g_query.text()));
    std::vector<std::pair<int, const Shown*>> rows;
    rows.reserve(g_rows.size());
    for (const Shown& r : g_rows) {
        const int how = wanted.empty() ? 0 : fit(r, wanted);
        if (how >= 0) rows.push_back({how, &r});
    }
    std::stable_sort(rows.begin(), rows.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
    const int count_found = static_cast<int>(rows.size());
    static std::string searched;
    if (searched != wanted) {
        searched = wanted;
        scroll = scroll_to = 0;
        chosen = -1;
    }
    const float w = std::round(std::min(720 * s, f.width * 0.92f));
    const float all = row_h * static_cast<float>(count_found);
    const float most_rows = std::max(3.0f, std::floor((f.height * 0.8f - top_h) / row_h));
    const float view = std::min(std::max(row_h * static_cast<float>(g_rows.size()), row_h), row_h * most_rows);
    const float h = top_h + view + std::round(16 * s);
    const ImVec2 a(std::round((f.width - w) / 2), std::round((f.height - h) / 2)), b(a.x + w, a.y + h);
    const float ping_x = b.x - pad, score_x = ping_x - std::round(90 * s);  // right edges of the numbers
    const float id_x = a.x + pad + std::round(40 * s), name_x = id_x + std::round(28 * s);
    const auto tint = [shown](ImU32 c, float part = 1.0f) { return theme::fade(c, shown * part); };
    const auto left = [&](float x, float y, const std::string& t, ImU32 c) {
        f.draw->AddText(f.font.text, size, ImVec2(x, theme::top_of(f.font.text, size, y)), c, t.c_str());
    };
    const auto right = [&](float x, float y, const std::string& t, ImU32 c) {
        left(std::round(x - theme::width(f.font.text, size, t)), y, t, c);
    };

    theme::panel(f.draw, a, b, 10 * s, s, shown);
    const std::string count = tr(Id::players_count, {{"count", std::to_string(g_rows.size())}});
    const float count_w = theme::width(f.font.text, size, count);
    f.draw->PushClipRect(a, ImVec2(b.x - pad - count_w - 16 * s, b.y), true);
    const float title = f.font.title->FontSize;
    f.draw->AddText(f.font.title, title, ImVec2(a.x + pad, theme::top_of(f.font.title, title, a.y + head / 2)),
                    tint(theme::kWhite), g_server.c_str());
    f.draw->PopClipRect();
    left(b.x - pad - count_w, a.y + head / 2, count, tint(theme::kGrey));
    f.draw->AddRectFilled(ImVec2(a.x + hair, a.y + head), ImVec2(b.x - hair, a.y + head + hair), tint(theme::kWhite, 0.09f));

    // What is typed, behind a magnifying glass.
    const ImVec2 box0(a.x + side, a.y + head + field_gap), box1(b.x - side, box0.y + field_h);
    const float box_y = (box0.y + box1.y) / 2, glass = std::round(5.5f * s), thick = std::max(1.0f, 1.6f * s);
    f.draw->AddRectFilled(box0, box1, tint(IM_COL32(0, 0, 0, 120)), 6 * s);
    f.draw->AddRect(box0, box1, wanted.empty() ? tint(theme::kWhite, 0.16f) : tint(theme::accent_light()), 6 * s, 0, hair);
    const ImVec2 lens(box0.x + pad - side + glass, box_y - 1.5f * s);
    f.draw->AddCircle(lens, glass, tint(theme::kGrey), 24, thick);
    f.draw->AddLine(ImVec2(lens.x + glass * 0.72f, lens.y + glass * 0.72f), ImVec2(lens.x + glass * 1.75f, lens.y + glass * 1.75f),
                    tint(theme::kGrey), thick);
    const std::string found = wanted.empty() ? std::string() : tr(Id::players_found, {{"count", std::to_string(count_found)}});
    const float text_x = lens.x + glass + std::round(14 * s), found_x = box1.x - (pad - side);
    if (!found.empty()) right(found_x, box_y, found, tint(theme::kGrey));
    else left(text_x, box_y, tr(Id::players_search), tint(theme::kGrey, 0.7f));
    ui::TextField::Look look;
    look.font = f.font.text;
    look.size = size;
    look.colour = tint(theme::kWhite);
    look.selection = tint(theme::accent());
    look.caret = live ? tint(theme::kWhite) : 0;
    const float text_end = found_x - theme::width(f.font.text, size, found) - std::round(16 * s);
    g_query.draw(f.draw, ImVec2(text_x, box0.y), ImVec2(text_end, box1.y), look, f.time);
    if (live && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && io.MousePos.x >= box0.x && io.MousePos.x < box1.x &&
        io.MousePos.y >= box0.y && io.MousePos.y < box1.y)
        g_query.point(io.MousePos.x, look, false);

    const float columns_y = box1.y + columns_h / 2;
    right(id_x, columns_y, "ID", tint(theme::kGrey));
    left(name_x, columns_y, tr(Id::players_name), tint(theme::kGrey));
    right(score_x, columns_y, tr(Id::players_score), tint(theme::kGrey));
    right(ping_x, columns_y, tr(Id::players_ping), tint(theme::kGrey));

    const float most = std::max(0.0f, all - view);
    if (live) scroll_to -= io.MouseWheel * 3 * row_h;
    const int steps = std::exchange(g_steps, 0);
    const bool enter = std::exchange(g_enter, false);
    if (live && count_found > 0 && (steps != 0 || enter)) {
        int at = -1;
        for (int i = 0; i < count_found && at < 0; ++i) {
            if (rows[static_cast<size_t>(i)].second->id == chosen) at = i;
        }
        if (steps != 0) {
            at = std::clamp(at < 0 ? 0 : at + steps, 0, count_found - 1);
            const float row_top = static_cast<float>(at) * row_h;
            scroll_to = std::clamp(scroll_to, row_top + row_h - view, row_top);
        }
        if (enter && at < 0 && !wanted.empty()) at = 0;  // the best one
        if (at >= 0) chosen = rows[static_cast<size_t>(at)].second->id;
        if (enter && at >= 0) {
            g_clicks.push_back(chosen);
            g_open = false;
        }
    }
    // The scroll bar: its grip is dragged, a click on the track jumps there.
    const ImVec2 view0(a.x + side, a.y + top_h), view1(b.x - side, view0.y + view);
    const float grip = most > 0 ? std::max(view * view / all, 36 * s) : view;
    const float bar0 = b.x - std::round(18 * s);
    static bool dragging = false;
    static float drag_y = 0, drag_scroll = 0;
    const bool on_bar = live && most > 0 && io.MousePos.x >= bar0 && io.MousePos.x < b.x && io.MousePos.y >= view0.y &&
                        io.MousePos.y < view1.y;
    if (on_bar && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        const float grip_top = view0.y + (view - grip) * scroll / most;
        if (io.MousePos.y < grip_top || io.MousePos.y >= grip_top + grip)
            scroll_to = (io.MousePos.y - view0.y - grip / 2) / (view - grip) * most;
        dragging = true;
        drag_y = io.MousePos.y;
        drag_scroll = std::clamp(scroll_to, 0.0f, most);
    }
    if (dragging && (!live || most <= 0 || !ImGui::IsMouseDown(ImGuiMouseButton_Left))) dragging = false;
    if (dragging) scroll_to = drag_scroll + (io.MousePos.y - drag_y) * most / std::max(view - grip, 1.0f);
    scroll_to = std::clamp(scroll_to, 0.0f, most);
    scroll = dragging ? scroll_to : theme::glide(scroll, scroll_to, 22.0f, f.dt);
    g_bar = {b.x - 8 * s, view0.y, view1.y, most > 0 ? scroll / most : 0.0f};
    const bool over = live && !on_bar && !dragging && io.MousePos.x >= view0.x && io.MousePos.x < view1.x &&
                      io.MousePos.y >= view0.y && io.MousePos.y < view1.y;
    const int hovered = over ? static_cast<int>((io.MousePos.y - view0.y + scroll) / row_h) : -1;
    f.draw->PushClipRect(view0, view1, true);
    const int first = static_cast<int>(scroll / row_h);
    const int last = std::min(count_found - 1, static_cast<int>((scroll + view - 1) / row_h));
    for (int i = first; i <= last; ++i) {
        const Shown& r = *rows[static_cast<size_t>(i)].second;
        const float top = view0.y + static_cast<float>(i) * row_h - scroll, middle = top + row_h / 2;
        const float ground = r.id == chosen ? 0.12f : i == hovered ? 0.055f : 0.0f;
        if (ground > 0)
            f.draw->AddRectFilled(ImVec2(view0.x, top + hair), ImVec2(view1.x, top + row_h - hair), tint(theme::kWhite, ground), 6 * s);
        if (r.me) {
            f.draw->AddRectFilled(ImVec2(view0.x, top + 8 * s), ImVec2(view0.x + std::round(3 * s), top + row_h - 8 * s),
                                  tint(theme::accent_light()), 2 * s);
        }
        right(id_x, middle, r.number, tint(theme::kGrey));
        left(name_x, middle, r.name, tint(theme::solid(r.rgb)));
        right(score_x, middle, r.score, tint(theme::kWhite));
        right(ping_x, middle, r.ping, tint(theme::kWhite));
        if (i == hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (r.id == chosen && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                g_clicks.push_back(r.id);
                g_open = false;
            }
            chosen = r.id;
        }
    }
    f.draw->PopClipRect();
    if (most > 0) {
        const float at = view0.y + (view - grip) * scroll / most, wide = dragging || on_bar ? 7 * s : 5 * s;
        f.draw->AddRectFilled(ImVec2(b.x - 4 * s - wide, at), ImVec2(b.x - 4 * s, at + grip),
                              tint(theme::kWhite, dragging ? 0.55f : on_bar ? 0.42f : 0.28f), 3 * s);
    }
}

}  // namespace sampde::scoreboard
