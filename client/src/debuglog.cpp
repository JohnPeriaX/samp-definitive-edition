#include "debuglog.h"

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <string>

namespace sampde::debuglog {
namespace {

constexpr size_t kFlushBytes = 32 * 1024;
constexpr ULONGLONG kFlushMs = 250;

std::atomic<bool> g_on{false};
HANDLE g_file = INVALID_HANDLE_VALUE;
CRITICAL_SECTION g_lock;
std::string g_buffer;
ULONGLONG g_flushed_at = 0;
// A line that comes again and again (a command polled every frame) is written once with a count.
std::string g_last;
unsigned g_repeats = 0;
std::atomic<unsigned> g_counters[static_cast<int>(Counter::Count)];
ULONGLONG g_counted_since = 0;

void write_out() {
    if (g_buffer.empty() || g_file == INVALID_HANDLE_VALUE) return;
    DWORD written = 0;
    WriteFile(g_file, g_buffer.data(), static_cast<DWORD>(g_buffer.size()), &written, nullptr);
    g_buffer.clear();
}

void append(const char* body) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char head[48];
    snprintf(head, sizeof(head), "%02u:%02u:%02u.%03u %6lu ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds,
             GetCurrentThreadId());
    EnterCriticalSection(&g_lock);
    if (g_last == body) {
        ++g_repeats;
    } else {
        if (g_repeats) {
            g_buffer += head;
            g_buffer += "  (the line before " + std::to_string(g_repeats) + " times more)\r\n";
            g_repeats = 0;
        }
        g_last = body;
        g_buffer += head;
        g_buffer += body;
        g_buffer += "\r\n";
    }
    const ULONGLONG now = GetTickCount64();
    if (g_buffer.size() >= kFlushBytes || now - g_flushed_at >= kFlushMs) {
        write_out();
        g_flushed_at = now;
    }
    LeaveCriticalSection(&g_lock);
}

}  // namespace

void open(const wchar_t* path) {
    InitializeCriticalSection(&g_lock);
    std::wstring prev(path);
    const size_t dot = prev.rfind(L'.');
    prev = (dot == std::wstring::npos ? prev : prev.substr(0, dot)) + L".prev.log";
    MoveFileExW(path, prev.c_str(), MOVEFILE_REPLACE_EXISTING);
    g_file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
    g_counted_since = GetTickCount64();
    g_on = g_file != INVALID_HANDLE_VALUE;
}

bool enabled() { return g_on.load(std::memory_order_relaxed); }

void line(const char* fmt, ...) {
    if (!enabled()) return;
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    append(buf);
}

void text(const char* line) {
    if (enabled()) append(line);
}

void flush() {
    if (!enabled()) return;
    EnterCriticalSection(&g_lock);
    write_out();
    LeaveCriticalSection(&g_lock);
}

void count(Counter c) {
    if (enabled()) g_counters[static_cast<int>(c)].fetch_add(1, std::memory_order_relaxed);
}

void tick() {
    if (!enabled()) return;
    count(Counter::GameFrame);
    const ULONGLONG now = GetTickCount64();
    if (now - g_counted_since < 1000) return;
    const double s = (now - g_counted_since) / 1000.0;
    g_counted_since = now;
    auto take = [](Counter c) { return g_counters[static_cast<int>(c)].exchange(0); };
    const unsigned frames = take(Counter::GameFrame), draws = take(Counter::Draw), scripts = take(Counter::Scripts),
                   peds = take(Counter::RemotePed), cars = take(Counter::RemoteVehicle);
    line("loop: game %.0f/s, drawn %.0f/s, scripts %.0f/s, other players' peds %.0f/s, their vehicles %.0f/s",
         frames / s, draws / s, scripts / s, peds / s, cars / s);
}

}  // namespace sampde::debuglog
