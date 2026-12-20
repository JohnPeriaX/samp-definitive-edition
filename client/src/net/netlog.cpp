#include "net/netlog.h"

#include <atomic>
#include <cstdarg>
#include <cstdio>

namespace sampde::net {
namespace {
std::atomic<LogSink> g_sink{nullptr};
std::atomic<bool> g_trace{false};
}  // namespace

void set_log_sink(LogSink sink) { g_sink = sink; }

void logf(const char* fmt, ...) {
    LogSink sink = g_sink;
    if (!sink) return;
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    sink(buf);
}

void set_trace(bool on) { g_trace = on; }
bool trace() { return g_trace; }

void log_hex(const char* what, const uint8_t* data, size_t len) {
    if (!g_trace) return;
    char line[3 * 96 + 64];
    size_t n = len > 96 ? 96 : len;
    int pos = snprintf(line, sizeof(line), "%s %zu:", what, len);
    for (size_t i = 0; i < n && pos < static_cast<int>(sizeof(line)) - 4; ++i)
        pos += snprintf(line + pos, sizeof(line) - pos, " %02X", data[i]);
    if (n < len) snprintf(line + pos, sizeof(line) - pos, " ...");
    logf("%s", line);
}

}  // namespace sampde::net
