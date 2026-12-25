#include "perf.h"

#include <windows.h>

#include <atomic>
#include <string>

#include "log.h"

namespace sampde::perf {
namespace {

constexpr int kParts = static_cast<int>(Part::Count);
constexpr const char* kNames[kParts] = {"vehicles", "players", "objects", "actors", "worn", "buildings", "pickups",
                                        "entrances", "walks", "camera", "orders", "local", "arrival", "overlay", "frame"};
constexpr double kEverySeconds = 10;

// In microseconds, summed and the worst, since the last report.
std::atomic<long long> g_sum[kParts], g_worst[kParts], g_count[kParts];
std::atomic<int> g_ahead;

long long ticks() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}
double per_ms() {
    static const double v = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return static_cast<double>(f.QuadPart) / 1000.0;
    }();
    return v;
}

}  // namespace

void add(Part part, double ms) {
    const int i = static_cast<int>(part);
    const long long us = static_cast<long long>(ms * 1000);
    g_sum[i] += us;
    ++g_count[i];
    long long worst = g_worst[i].load();
    while (us > worst && !g_worst[i].compare_exchange_weak(worst, us)) {
    }
}

Scope::Scope(Part part) : part_(part), start_(ticks()) {}
Scope::~Scope() { add(part_, static_cast<double>(ticks() - start_) / per_ms()); }

void went_ahead() { ++g_ahead; }

void frame() {
    static long long last = 0, since = 0;
    const long long now = ticks();
    if (last) add(Part::Frame, static_cast<double>(now - last) / per_ms());
    last = now;
    if (!since) since = now;
    if (static_cast<double>(now - since) / per_ms() < kEverySeconds * 1000) return;
    since = now;
    const int f = static_cast<int>(Part::Frame);
    const long long frames = g_count[f].exchange(0), frame_sum = g_sum[f].exchange(0), frame_worst = g_worst[f].exchange(0);
    std::string text;
    char buf[96];
    for (int i = 0; i < kParts; ++i) {
        if (i == f) continue;
        const long long n = g_count[i].exchange(0), sum = g_sum[i].exchange(0), worst = g_worst[i].exchange(0);
        if (!n) continue;
        snprintf(buf, sizeof(buf), " %s %.2f/%.1f", kNames[i], sum / 1000.0 / n, worst / 1000.0);
        text += buf;
    }
    if (!frames) return;
    SLOG("perf: %.0f fps (frame %.1f ms, worst %.1f), %d begun without a wait; ms per frame, mean/worst:%s",
         frames * 1000000.0 / frame_sum, frame_sum / 1000.0 / frames, frame_worst / 1000.0, g_ahead.exchange(0), text.c_str());
}

}  // namespace sampde::perf
