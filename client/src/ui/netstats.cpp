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
#include <vector>

#include "ui/overlay.h"
#include "ui/text.h"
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
    static float frames = 0, time = 0, fps = 0, slowest = 0, worst = 0, machine_age = 1;
    frames += 1;
    time += f.dt;
    slowest = std::max(slowest, f.dt);
    if (time >= 0.5f) {
        fps = frames / time;
        worst = slowest * 1000;
        frames = time = slowest = 0;
    }
    if (g_held && !(GetAsyncKeyState(VK_F5) & 0x8000)) hold(false);  // let go while the game did not hear it
    if (!visible()) return;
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

    // SA-MP's CNetStats::Draw: its lines in its order, then RakNet's StatisticsToString (level 4).
    std::vector<text::Rich> lines;
    char t[192];
    const auto add = [&](uint32_t rgb, const char* format, auto... values) {
        snprintf(t, sizeof(t), format, values...);
        lines.push_back({{rgb, t}});
    };
    constexpr uint32_t kTitle = 0x8888EE, kLine = 0xFFFFFF, kOurs = 0xC8C8C8;
    const auto u = [](uint64_t v) { return static_cast<unsigned long long>(v); };
    add(kTitle, "Client Network Stats");
    add(kLine, "Download Rate: %.2f KB/s", n.in_kb);
    add(kLine, "Upload Rate: %.2f KB/s", n.out_kb);
    add(kLine, "Vehicles: %d", n.vehicles);
    add(kLine, "Vehicle Models: %d", n.vehicle_models);
    add(kLine, "Vehicle Models Loaded: %d", n.models_loaded);
    add(kLine, "RWObjects: %d", n.objects);
    add(kLine, "PedSlotsUsed: %d", n.ped_slots);
    add(kLine, "ObjectSlotsUsed: %d", n.object_slots);
    add(kLine, "ShotCompMode: %u", n.shot_comp);
    add(kLine, "FreeIDEs: %d", n.free_models);
    add(kLine, n.in_car ? "InCar Send Rate: %u" : "OnFoot Send Rate: %u", n.send_rate);
    // This game streams into video memory: what it uses of it, what Windows gives it, and the PC's memory.
    add(kLine, "Streaming Mem: %.0fMB Total: %.0fMB System: %.0fMB", std::max(m.vram_mb, 0.0), m.vram_budget_mb,
        m.ram_gb * 1024.0);
    add(kLine, "Process Mem: %.0fKB Working Set: %.0fKB", std::max(m.game_mb, 0.0) * 1024.0,
        std::max(m.working_set_mb, 0.0) * 1024.0);
    add(kLine, "Messages in Send buffer: %llu", u(n.queued));
    add(kLine, "Messages sent: %llu", u(n.sent));
    add(kLine, "Bytes sent: %llu", u(n.bytes_out));
    add(kLine, "Acks sent: %llu", u(n.acks_out));
    add(kLine, "Acks in send buffer: %llu", u(n.acks_waiting));
    add(kLine, "Messages waiting for ack: %llu", u(n.unacked));
    add(kLine, "Messages resent: %llu", u(n.resent));
    add(kLine, "Bytes resent: %llu", u(n.bytes_resent));
    add(kLine, "Packetloss: %.1f%%", n.bytes_out ? 100.0 * static_cast<double>(n.bytes_resent) / static_cast<double>(n.bytes_out) : 0.0);
    add(kLine, "Messages received: %llu", u(n.received));
    add(kLine, "Bytes received: %llu", u(n.bytes_in));
    add(kLine, "Acks received: %llu", u(n.acks_in));
    add(kLine, "Duplicate acks received: %llu", u(n.acks_in_twice));
    // Ours, after SA-MP's.
    lines.push_back({});
    if (n.online) add(kOurs, "Ping: %u ms, messages of the server lost: %llu", n.ping, u(n.lost));
    add(kOurs, "FPS: %.0f, slowest frame %.0f ms", fps, worst);
    add(kOurs, "GPU: %s", m.gpu.c_str());
    if (m.threads > 0) add(kOurs, "CPU: %s (%d threads)", m.cpu.c_str(), m.threads);
    if (m.game_cpu >= 0 && m.all_cpu >= 0) add(kOurs, "CPU load: game %.0f%%, all %.0f%%", m.game_cpu, m.all_cpu);
    if (m.ram_gb > 0) add(kOurs, "RAM: %.1f of %.1f GB", m.ram_used_gb, m.ram_gb);

    // As SA-MP draws them: plain lines over the game where the chat is, with the chat's letters.
    ImFont* font = f.font.chat;
    const float s = f.ui, size = font->FontSize, step = std::round(size * 1.12f);
    const float left = std::round(12 * s), edge = std::max(1.0f, std::round(s));
    float y = std::round(10 * s);
    for (const text::Rich& line : lines) {
        if (!line.empty()) text::draw(f.draw, font, size, ImVec2(left, y), line, {edge, 1.0f});
        y += line.empty() ? std::round(step * 0.5f) : step;
    }
}

}  // namespace sampde::netstats
