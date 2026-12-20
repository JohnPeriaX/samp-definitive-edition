#include "log.h"

#include "debuglog.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace sampde::log {
namespace {

HANDLE g_file = INVALID_HANDLE_VALUE;
CRITICAL_SECTION g_lock;
ULONGLONG g_start_ms = 0;
constexpr size_t kRecent = 40;
std::string g_recent[kRecent];  // the last lines, g_lock held
size_t g_recent_next = 0;

}  // namespace

void open(const wchar_t* path) {
    InitializeCriticalSection(&g_lock);
    g_start_ms = GetTickCount64();
    // Keep the previous run (e.g. one that crashed) as <name>.prev.log.
    std::wstring prev(path);
    const size_t dot = prev.rfind(L'.');
    prev = (dot == std::wstring::npos ? prev : prev.substr(0, dot)) + L".prev.log";
    MoveFileExW(path, prev.c_str(), MOVEFILE_REPLACE_EXISTING);
    // Shared read/write so the log can be watched while the game runs.
    g_file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
}

void write(const char* fmt, ...) {
    if (g_file == INVALID_HANDLE_VALUE) return;

    char buf[2048];
    const ULONGLONG t = GetTickCount64() - g_start_ms;
    const int head = snprintf(buf, sizeof(buf), "[%5llu.%03llu %6lu] ", t / 1000, t % 1000, GetCurrentThreadId());

    // Keep two bytes for the line break.
    const size_t avail = sizeof(buf) - static_cast<size_t>(head) - 2;
    va_list ap;
    va_start(ap, fmt);
    const int body = vsnprintf(buf + head, avail, fmt, ap);
    va_end(ap);

    size_t len = static_cast<size_t>(head) + (body < 0 ? 0 : std::min(static_cast<size_t>(body), avail - 1));
    buf[len++] = '\r';
    buf[len++] = '\n';

    EnterCriticalSection(&g_lock);
    DWORD written = 0;
    WriteFile(g_file, buf, static_cast<DWORD>(len), &written, nullptr);
    g_recent[g_recent_next++ % kRecent].assign(buf, len - 2);
    LeaveCriticalSection(&g_lock);
    if (debuglog::enabled()) {
        buf[len - 2] = '\0';
        debuglog::text(buf + head);
    }
}

bool recent(std::string& out) {
    if (g_file == INVALID_HANDLE_VALUE) return false;
    for (int i = 0; i < 50; ++i) {
        if (TryEnterCriticalSection(&g_lock)) {
            const size_t n = std::min(g_recent_next, kRecent);
            for (size_t k = g_recent_next - n; k < g_recent_next; ++k) out += "  " + g_recent[k % kRecent] + "\r\n";
            LeaveCriticalSection(&g_lock);
            return true;
        }
        Sleep(10);
    }
    return false;
}

std::string utf8(const wchar_t* text, int len) {
    if (!text) return "(null)";
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, text, len, nullptr, 0, nullptr, nullptr);
    if (bytes <= 0) return {};
    std::string out(static_cast<size_t>(bytes), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, len, out.data(), bytes, nullptr, nullptr);
    if (len < 0 && !out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

}  // namespace sampde::log
