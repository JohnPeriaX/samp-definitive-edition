#include "ui/netstats.h"

#include <windows.h>
#include <d3d11.h>
#include <dxgi1_4.h>
#include <psapi.h>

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
std::atomic<bool> g_held{false};  // F5 is down
std::mutex g_mutex;
Figures g_figures;

// The PC the game runs on and how much of it the game takes, looked at once a second while F5 is open.
struct Machine {
    bool named = false;
    std::string gpu = "-", cpu = "-";
    int threads = 0;
    double game_cpu = -1, all_cpu = -1;              // per cent of the whole processor
    double game_mb = -1, ram_used_gb = 0, ram_gb = 0;  // the game's own memory; the PC's in use and in all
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
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)))
        m.game_mb = static_cast<double>(memory.PrivateUsage) / 1048576.0;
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

// A value too long for the panel ends with "...".
std::string fit(ImFont* font, float size, std::string text, float room) {
    if (theme::width(font, size, text) <= room) return text;
    while (text.size() > 1 && theme::width(font, size, text + "...") > room) {
        text.pop_back();
        while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80) text.pop_back();  // whole letters
    }
    return text + "...";
}

}  // namespace

void toggle() { g_visible = !g_visible; }

void hold(bool down) {
    g_held = down;
    if (!down) g_visible = false;
}

bool visible() { return g_visible || g_held; }

void publish(const Figures& figures) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_figures = figures;
}

void draw(const overlay::Frame& f) {
    static float alpha = 0, frames = 0, time = 0, fps = 0, slowest = 0, worst = 0, machine_age = 1;
    frames += 1;
    time += f.dt;
    slowest = std::max(slowest, f.dt);
    if (time >= 0.5f) {
        fps = frames / time;
        worst = slowest * 1000;
        frames = time = slowest = 0;
    }
    if (g_held && !(GetAsyncKeyState(VK_F5) & 0x8000)) hold(false);  // let go while the game did not hear it
    alpha = visible() ? 255.0f : 0.0f;  // at once, as SA-MP swaps it with the chat
    if (alpha <= 0) return;
    machine_age += f.dt;
    if (machine_age >= 1.0f) {
        machine_age = 0;
        look_at_machine(g_machine);
    }
    const Machine& m = g_machine;

    Figures n;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        n = g_figures;
    }
    constexpr int kNet = 7, kRows = 13;
    struct Row {
        const char* name;
        std::string value;
    } rows[kRows] = {{"FPS", ""},
                     {"Самый долгий кадр", ""},
                     {"Пинг", "-"},
                     {"Приём", "-"},
                     {"Отдача", "-"},
                     {"Потеряно", "-"},
                     {"Отправлено заново", "-"},
                     {"Видеокарта", m.gpu},
                     {"Видеопамять игры", "-"},
                     {"Процессор", m.cpu},
                     {"Загрузка процессора", "-"},
                     {"Память игры", "-"},
                     {"Память ПК", "-"}};
    char text[96];
    const auto put = [&](int row, const char* format, auto... values) {
        snprintf(text, sizeof(text), format, values...);
        rows[row].value = text;
    };
    const auto u = [](uint64_t v) { return static_cast<unsigned long long>(v); };
    put(0, "%.0f", fps);
    put(1, "%.0f мс", worst);
    if (n.online) {
        put(2, "%u мс", n.ping);
        put(3, "%.1f КБ/с", n.in_kb);
        put(4, "%.1f КБ/с", n.out_kb);
        put(5, "%llu из %llu", u(n.lost), u(n.received + n.lost));
        put(6, "%llu из %llu", u(n.resent), u(n.sent));
    }
    if (m.vram_mb >= 0) put(8, "%.0f из %.0f МБ", m.vram_mb, m.vram_budget_mb);
    if (m.game_cpu >= 0 && m.all_cpu >= 0) put(10, "игра %.0f%%, всего %.0f%%", m.game_cpu, m.all_cpu);
    if (m.game_mb >= 0) put(11, "%.0f МБ", m.game_mb);
    if (m.ram_gb > 0) put(12, "%.1f из %.1f ГБ", m.ram_used_gb, m.ram_gb);
    if (m.threads > 0 && m.cpu != "-") rows[9].value = m.cpu + " (" + std::to_string(m.threads) + ")";

    const float s = f.ui, size = std::round(f.font.text->FontSize * 0.85f), step = std::round(26 * s), pad = std::round(16 * s);
    const float gap = std::round(14 * s), split = std::round(10 * s);  // between a name and its value; the two parts
    const float shown = alpha / 255;
    float names = 0;
    for (const Row& row : rows) names = std::max(names, theme::width(f.font.text, size, row.name));
    const float width = std::round(std::max(310 * s, names + gap + 250 * s) + 2 * pad);
    const float room = width - 2 * pad - names - gap;
    const ImVec2 a(std::round(12 * s), std::round(10 * s));  // where the chat is
    const ImVec2 b(a.x + width, a.y + step * kRows + split + pad);
    theme::panel(f.draw, a, b, 8 * s, s, shown);
    float y = a.y + pad / 2 + step / 2;
    for (int i = 0; i < kRows; ++i) {
        if (i == kNet) {  // the connection above, the PC below
            const float line = std::round(y - step / 2 + split / 2);
            f.draw->AddLine(ImVec2(a.x + pad, line), ImVec2(b.x - pad, line), theme::fade(IM_COL32(255, 255, 255, 40), shown),
                            std::max(1.0f, std::round(s)));
            y += split;
        }
        const Row& row = rows[i];
        const std::string value = fit(f.font.text, size, row.value, room);
        const float top = theme::top_of(f.font.text, size, y);
        f.draw->AddText(f.font.text, size, ImVec2(a.x + pad, top), theme::fade(theme::kGrey, shown), row.name);
        f.draw->AddText(f.font.text, size, ImVec2(std::round(b.x - pad - theme::width(f.font.text, size, value)), top),
                        theme::fade(theme::kWhite, shown), value.c_str());
        y += step;
    }
}

}  // namespace sampde::netstats
