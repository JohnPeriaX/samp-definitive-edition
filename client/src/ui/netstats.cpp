#include "ui/netstats.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <psapi.h>

#include <imgui.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>
#include <string>

#include "lang.h"
#include "ui/chat.h"
#include "ui/figures.h"
#include "ui/overlay.h"
#include "ui/theme.h"

namespace sampde::netstats {
namespace {

using lang::Id;
using lang::tr;

constexpr int kLossSeconds = 10;  // the loss is of this time: of a whole session it says nothing about now

std::atomic<bool> g_visible{false};
std::atomic<bool> g_held{false};  // F5 is down
std::mutex g_mutex;               // guards the next four
Figures g_figures, g_a_second_ago;
uint64_t g_added_at = 0;
Minute<Traffic> g_traffic;

// The PC the game runs on and how much of it the game takes, looked at once a second while F5 is open.
struct Machine {
    bool named = false;
    std::string gpu = "-", cpu = "-";
    int threads = 0;
    double game_cpu = -1, all_cpu = -1;              // per cent of the whole processor
    double game_mb = -1, ram_used_gb = 0, ram_gb = 0;  // the game's own memory; the PC's in use and in all
    double working_set_mb = -1;                        // of the game's memory, what is in RAM now
    double vram_mb = -1, vram_budget_mb = 0;          // the game's video memory, and what Windows lets it have
};

Machine g_machine;
IDXGIAdapter3* g_adapter = nullptr;  // for the video memory, kept

std::string utf8(const wchar_t* text) {
    char out[256] = {};
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out, sizeof(out) - 1, nullptr, nullptr);
    return out;
}

// Without the padding and doubled spaces some processors have in their names.
std::string tidy(std::string s) {
    std::string out;
    for (const char c : s) {
        if (c == ' ' && (out.empty() || out.back() == ' ')) continue;
        out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out.empty() ? "-" : out;
}

void name_the_machine(Machine& m) {
    m.named = true;
    char cpu[256] = {};
    DWORD size = sizeof(cpu) - 1;
    if (RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString",
                     RRF_RT_REG_SZ, nullptr, cpu, &size) == ERROR_SUCCESS)
        m.cpu = tidy(cpu);
    m.threads = static_cast<int>(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
    // The adapter of the device the game draws with.
    ID3D11Device* device = overlay::device();
    IDXGIDevice* dxgi = nullptr;
    if (device && SUCCEEDED(device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi)))) {
        IDXGIAdapter* adapter = nullptr;
        if (SUCCEEDED(dxgi->GetAdapter(&adapter))) {
            DXGI_ADAPTER_DESC desc = {};
            if (SUCCEEDED(adapter->GetDesc(&desc))) m.gpu = tidy(utf8(desc.Description));
            adapter->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&g_adapter));
            adapter->Release();
        }
        dxgi->Release();
    }
}

uint64_t ticks(const FILETIME& t) { return static_cast<uint64_t>(t.dwHighDateTime) << 32 | t.dwLowDateTime; }

void look_at_machine(Machine& m) {
    if (!m.named) name_the_machine(m);
    static uint64_t last_wall = 0, last_game = 0, last_idle = 0, last_all = 0;
    FILETIME now, made, ended, kernel, user, idle;
    GetSystemTimeAsFileTime(&now);
    const uint64_t wall = ticks(now);
    if (GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user)) {
        const uint64_t game = ticks(kernel) + ticks(user);
        if (last_wall && wall > last_wall && m.threads > 0)
            m.game_cpu = std::clamp(100.0 * static_cast<double>(game - last_game) /
                                        (static_cast<double>(wall - last_wall) * m.threads), 0.0, 100.0);
        last_game = game;
    }
    last_wall = wall;
    if (GetSystemTimes(&idle, &kernel, &user)) {  // the kernel's time counts the idle time too
        const uint64_t quiet = ticks(idle), all = ticks(kernel) + ticks(user);
        if (last_all && all > last_all)
            m.all_cpu = std::clamp(100.0 * (1.0 - static_cast<double>(quiet - last_idle) / static_cast<double>(all - last_all)),
                                   0.0, 100.0);
        last_idle = quiet;
        last_all = all;
    }
    PROCESS_MEMORY_COUNTERS_EX memory = {};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory))) {
        m.game_mb = static_cast<double>(memory.PrivateUsage) / 1048576.0;
        m.working_set_mb = static_cast<double>(memory.WorkingSetSize) / 1048576.0;
    }
    MEMORYSTATUSEX pc = {};
    pc.dwLength = sizeof(pc);
    if (GlobalMemoryStatusEx(&pc)) {
        m.ram_gb = static_cast<double>(pc.ullTotalPhys) / 1073741824.0;
        m.ram_used_gb = static_cast<double>(pc.ullTotalPhys - pc.ullAvailPhys) / 1073741824.0;
    }
    DXGI_QUERY_VIDEO_MEMORY_INFO video = {};
    if (g_adapter && SUCCEEDED(g_adapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &video))) {
        m.vram_mb = static_cast<double>(video.CurrentUsage) / 1048576.0;
        m.vram_budget_mb = static_cast<double>(video.Budget) / 1048576.0;
    }
}

// The frames of the game, counted all the time.
struct Pace {
    float fps = 0, slowest = 0;  // of one second; the longest frame in ms
};
Minute<Pace> g_pace;

void count_frame(double now) {
    static double last = 0, second = 0;
    static int frames = 0;
    static float slowest = 0;
    if (last > 0) {
        ++frames;
        slowest = std::max(slowest, static_cast<float>((now - last) * 1000));
    } else {
        second = now;
    }
    last = now;
    if (now - second < 1) return;
    g_pace.add({static_cast<float>(frames / (now - second)), slowest});
    second = now;
    frames = 0;
    slowest = 0;
}

float slowest_of(int seconds) {
    float most = 0;
    for (int i = std::max(0, g_pace.count() - seconds); i < g_pace.count(); ++i) most = std::max(most, g_pace.at(i).slowest);
    return most;
}

// --- drawing --------------------------------------------------------------------------------------

constexpr uint32_t kGround = 0x111214;  // of the window, see theme::panel()
constexpr float kTile = 0.05f;          // white over it

ImU32 colour_of(Grade grade) {
    return grade == Grade::kGood ? theme::solid(0x0AAC23) : theme::solid(grade == Grade::kFair ? 0xFBB315 : 0xDC3C3D);
}

struct Pen {
    const overlay::Frame& f;
    float s, size, alpha;

    ImU32 tint(ImU32 colour, float part = 1) const { return theme::fade(colour, alpha * part); }
    void left(float x, float y, const std::string& t, ImU32 colour) const {
        f.draw->AddText(f.font.text, size, ImVec2(std::round(x), theme::top_of(f.font.text, size, y)), tint(colour), t.c_str());
    }
    float width(const std::string& t) const { return theme::width(f.font.text, size, t); }
    void right(float x, float y, const std::string& t, ImU32 colour) const { left(x - width(t), y, t, colour); }
};

// The last minute, the newest second at the right edge. most: the value at the upper edge, 0 is at the lower one.
template <typename Value>
void plot(const Pen& pen, const ImVec2& a, const ImVec2& b, int count, float most, bool columns, Value&& value) {
    ImDrawList* list = pen.f.draw;
    const float s = pen.s, step = (b.x - a.x) / (Minute<Pace>::kMost - 1), hair = std::max(1.0f, std::round(s));
    list->AddRectFilled(ImVec2(a.x, b.y), ImVec2(b.x, b.y + hair), pen.tint(theme::kWhite, 0.16f));
    std::array<ImVec2, Minute<Pace>::kMost> points;
    for (int i = 0; i < count; ++i)
        points[static_cast<size_t>(i)] = ImVec2(b.x - step * static_cast<float>(count - 1 - i),
                                                b.y - (b.y - a.y) * std::clamp(value(i) / most, 0.0f, 1.0f));
    const ImU32 ink = theme::accent_light();
    if (columns) {
        for (int i = 0; i < count; ++i) {
            const ImVec2& p = points[static_cast<size_t>(i)];
            if (p.y < b.y) list->AddRectFilled(ImVec2(p.x - s, p.y), ImVec2(p.x + s, b.y), pen.tint(ink), s);
        }
        return;
    }
    if (count < 2) return;
    const ImDrawListFlags flags = list->Flags;
    list->Flags &= ~ImDrawListFlags_AntiAliasedFill;  // else every second's edge shows in the wash
    for (size_t i = 1; i < static_cast<size_t>(count); ++i) {
        const ImVec2 strip[] = {points[i - 1], points[i], ImVec2(points[i].x, b.y), ImVec2(points[i - 1].x, b.y)};
        list->AddConvexPolyFilled(strip, 4, pen.tint(ink, 0.12f));
    }
    list->Flags = flags;
    list->AddPolyline(points.data(), count, pen.tint(ink), 0, 2 * s);
    const ImVec2& now = points[static_cast<size_t>(count - 1)];
    list->AddCircleFilled(now, 6 * s, pen.tint(theme::solid(theme::mix(kGround, 0xFFFFFF, kTile))), 20);
    list->AddCircleFilled(now, 4 * s, pen.tint(ink), 20);
}

struct Tile {
    const char* label;
    std::string value;
    const char* unit;
    Verdict verdict;
    std::string range;  // of the last minute
};

constexpr float kTileHeight = 160;

// Its frame and words. Gives back where the plot goes.
std::pair<ImVec2, ImVec2> draw_tile(const Pen& pen, const ImVec2& at, float w, const Tile& t) {
    const overlay::Frame& f = pen.f;
    const float s = pen.s, in = std::round(14 * s), x0 = at.x + in, x1 = at.x + w - in;
    f.draw->AddRectFilled(at, ImVec2(at.x + w, at.y + std::round(kTileHeight * s)), pen.tint(theme::kWhite, kTile), 8 * s);
    const float label_y = at.y + 24 * s;
    pen.left(x0, label_y, t.label, theme::kGrey);
    const float dot = 5 * s, word = pen.width(tr(t.verdict.word));
    pen.right(x1, label_y, tr(t.verdict.word), theme::kWhite);
    f.draw->AddCircleFilled(ImVec2(x1 - word - 12 * s, label_y), dot, pen.tint(colour_of(t.verdict.grade)), 20);

    ImFont* big = f.font.figure;
    const float top = theme::top_of(big, big->FontSize, at.y + 63 * s);
    f.draw->AddText(big, big->FontSize, ImVec2(x0, top), pen.tint(theme::kWhite), t.value.c_str());
    const float base = top + big->Ascent;
    f.draw->AddText(f.font.text, pen.size, ImVec2(std::round(x0 + theme::width(big, big->FontSize, t.value) + 7 * s), std::round(base - f.font.text->Ascent)),
                    pen.tint(theme::kGrey), t.unit);

    const float foot_y = at.y + 143 * s;
    pen.left(x0, foot_y, tr(Id::network_minute), theme::kGrey);
    pen.right(x1, foot_y, t.range, theme::kGrey);
    return {ImVec2(x0, at.y + std::round(90 * s)), ImVec2(x1 - 6 * s, at.y + std::round(126 * s))};
}

std::string range_of(int count, float least, float most) {
    if (!count) return "-";
    const std::string low = number(least), high = number(most);
    return low == high ? low : low + "\xE2\x80\x93" + high;
}

}  // namespace

void toggle() { g_visible = !g_visible; }

void hold(bool down) {
    g_held = down;
    if (!down) g_visible = false;
}

bool visible() { return g_visible || g_held; }

void publish(const Figures& figures, uint64_t now) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_figures = figures;
    if (!figures.online || figures.received < g_a_second_ago.received) {  // another connection
        g_traffic.clear();
        g_a_second_ago = figures;
        g_added_at = now;
        return;
    }
    if (now - g_added_at < 1000) return;
    const Figures& was = g_a_second_ago;
    const auto more = [](uint64_t a, uint64_t b) { return static_cast<uint32_t>(a > b ? a - b : 0); };
    g_traffic.add({figures.ping, more(figures.received, was.received), more(figures.lost, was.lost), more(figures.sent, was.sent),
                   more(figures.resent, was.resent)});
    g_a_second_ago = figures;
    g_added_at = now;
}

void draw(const overlay::Frame& f) {
    static float machine_age = 1, shown = 0;
    count_frame(f.time);
    if (g_held && !(GetAsyncKeyState(VK_F5) & 0x8000)) hold(false);  // let go while the game did not hear it
    if (!visible() || chat::typing()) {
        shown = 0;
        return;
    }
    shown = std::min(1.0f, shown + f.dt / 0.12f);
    machine_age += f.dt;
    if (machine_age >= 1.0f) {
        machine_age = 0;
        look_at_machine(g_machine);
    }
    const Machine& m = g_machine;
    Figures n;
    Minute<Traffic> traffic;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        n = g_figures;
        traffic = g_traffic;
    }

    const float s = f.ui, hair = std::max(1.0f, std::round(s)), pad = std::round(18 * s), gap = std::round(12 * s);
    const float row = std::round(28 * s), between = std::round(40 * s), in = std::round(14 * s);
    const Pen pen{f, s, f.font.text->FontSize, theme::ease(shown)};
    const std::string dash = "-";
    const auto of = [](const std::string& part, const std::string& all) { return tr(Id::network_part, {{"part", part}, {"all", all}}); };
    const auto with = [](Id text, const std::string& figure) { return tr(text, {{"number", figure}}); };

    const std::pair<const char*, std::string> left[] = {
        {tr(Id::network_received), n.online ? with(Id::network_speed, number(n.in_kb, 1)) : dash},
        {tr(Id::network_sent), n.online ? with(Id::network_speed, number(n.out_kb, 1)) : dash},
        {tr(Id::network_not_arrived), n.online ? of(number(static_cast<double>(n.lost)), number(static_cast<double>(n.received + n.lost))) : dash},
        {tr(Id::network_sent_again), n.online ? of(number(static_cast<double>(n.resent)), number(static_cast<double>(n.sent))) : dash},
        {tr(Id::network_waiting), n.online ? number(static_cast<double>(n.queued)) : dash},
        {tr(Id::network_sync), n.online ? with(Id::network_sync_rate, number(n.send_rate)) : dash},
        {tr(Id::network_lag_comp), !n.online ? dash : tr(n.shot_comp == 0 ? Id::network_lag_comp_on : n.shot_comp == 1 ? Id::network_lag_comp_place : Id::network_lag_comp_off)},
    };
    const std::pair<const char*, std::string> right[] = {
        {tr(Id::network_vehicles), number(n.vehicles)},
        {tr(Id::network_people), number(n.people)},
        {tr(Id::network_objects), number(n.objects)},
        {tr(Id::network_longest_frame), with(Id::network_time, number(slowest_of(Minute<Pace>::kMost)))},
        {tr(Id::network_video_memory), m.vram_mb < 0 ? dash : of(number(m.vram_mb / 1024, 1), with(Id::network_gb, number(m.vram_budget_mb / 1024, 1)))},
        {tr(Id::network_memory), m.ram_gb <= 0 ? dash : of(number(m.ram_used_gb, 1), with(Id::network_gb, number(m.ram_gb, 1)))},
        {tr(Id::network_processor), m.game_cpu < 0 || m.all_cpu < 0 ? dash : tr(Id::network_processor_use, {{"game", number(m.game_cpu)}, {"all", number(m.all_cpu)}})},
    };
    constexpr int kRows = static_cast<int>(std::size(left));
    static_assert(std::size(left) == std::size(right));
    // Wide enough for the words of the language. It grows with the figures but does not shrink while it is open.
    static float widest = 0;
    if (shown <= f.dt / 0.12f) widest = 0;
    for (int i = 0; i < kRows; ++i) {
        for (const auto& r : {left[i], right[i]}) widest = std::max(widest, pen.width(r.first) + 18 * s + pen.width(r.second));
    }
    const float w = std::round(std::min(std::max(780 * s, 2 * (widest + pad + in) + between), f.width - 24 * s));

    const float tile_h = std::round(kTileHeight * s), rows_h = row * kRows, foot_h = std::round(40 * s);
    const ImVec2 a(std::round(12 * s), std::round(10 * s)), b(a.x + w, a.y + pad + tile_h + std::round(12 * s) + rows_h + std::round(10 * s) + foot_h);
    theme::panel(f.draw, a, b, 10 * s, s, pen.alpha);

    // How it is now, and how it was in the last minute.
    const float tile_w = std::floor((w - 2 * pad - 2 * gap) / 3);
    const auto tile_at = [&](int i) { return ImVec2(a.x + pad + (tile_w + gap) * static_cast<float>(i), a.y + pad); };
    float least = 0, most = 0, count = 0;
    for (int i = 0; i < traffic.count(); ++i) {
        const Traffic& t = traffic.at(i);
        const float ping = static_cast<float>(t.ping);
        least = i ? std::min(least, ping) : ping;
        most = std::max(most, ping);
        count += static_cast<float>(t.lost + t.resent);
    }
    const Verdict nobody = {Grade::kPoor, Id::network_no_connection};
    const float percent = loss(traffic, kLossSeconds);
    auto area = draw_tile(pen, tile_at(0), tile_w, {tr(Id::network_ping), n.online ? number(n.ping) : dash, n.online ? tr(Id::network_ms) : "",
                                                    n.online ? ping_is(n.ping) : nobody, range_of(traffic.count(), least, most)});
    plot(pen, area.first, area.second, traffic.count(), std::max(100.0f, most * 1.1f), false,
         [&](int i) { return static_cast<float>(traffic.at(i).ping); });
    area = draw_tile(pen, tile_at(1), tile_w, {tr(Id::network_loss), n.online ? number(percent > 0 ? std::max(percent, 0.1f) : 0, percent > 0 && percent < 10 ? 1 : 0) : dash, n.online ? "%" : "",
                                               n.online ? loss_is(percent) : nobody, tr(Id::network_lost_count, {{"count", number(count)}})});
    plot(pen, area.first, area.second, traffic.count(), 5, true,
         [&](int i) { return static_cast<float>(traffic.at(i).lost + traffic.at(i).resent); });
    for (int i = 0; i < g_pace.count(); ++i) {
        least = i ? std::min(least, g_pace.at(i).fps) : g_pace.at(i).fps;
        most = i ? std::max(most, g_pace.at(i).fps) : g_pace.at(i).fps;
    }
    const float fps = g_pace.count() ? g_pace.at(g_pace.count() - 1).fps : 0;
    area = draw_tile(pen, tile_at(2), tile_w, {"FPS", number(fps), "", fps_is(fps, slowest_of(5)), range_of(g_pace.count(), least, most)});
    plot(pen, area.first, area.second, g_pace.count(), std::max(60.0f, most * 1.1f), false, [](int i) { return g_pace.at(i).fps; });

    const float rows_y = a.y + pad + tile_h + std::round(12 * s);
    const float column = std::floor((w - 2 * pad - 2 * in - between) / 2);
    const auto rows = [&](float x, const auto& all) {
        for (int i = 0; i < kRows; ++i) {
            const float y = rows_y + row * (static_cast<float>(i) + 0.5f);
            pen.left(x, y, all[i].first, theme::kGrey);
            pen.right(x + column, y, all[i].second, theme::kWhite);
        }
    };
    rows(a.x + pad + in, left);
    rows(a.x + pad + in + column + between, right);

    // The PC, for those who look at a picture of this.
    const float line = b.y - foot_h;
    f.draw->AddRectFilled(ImVec2(a.x + hair, line), ImVec2(b.x - hair, line + hair), pen.tint(theme::kWhite, 0.09f));
    std::string pc = short_name(m.gpu) + ", " + short_name(m.cpu);
    if (m.threads > 0) pc += ", " + tr(Id::network_threads, {{"count", number(m.threads)}});
    f.draw->PushClipRect(ImVec2(a.x + pad, line), ImVec2(b.x - pad, b.y), true);
    pen.left(a.x + pad + in, line + foot_h / 2, pc, theme::kGrey);
    f.draw->PopClipRect();
}

}  // namespace sampde::netstats
