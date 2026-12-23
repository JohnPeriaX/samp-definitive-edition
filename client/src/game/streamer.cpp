#include "game/streamer.h"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "game/memory.h"
#include "game/offsets.h"
#include "log.h"
#include "ui/overlay.h"

namespace sampde::streamer {
namespace {

using mem::at;
using mem::field;

constexpr int32_t kFramesInHaste = 2, kTemporaryInHaste = 128;  // frames for a round; megabytes on their way
constexpr int kMostPool = 4000, kStep = 100, kWorthIt = 200;    // megabytes; all of a town at its best takes 4300
constexpr int kRoomToTurn = 2000;                               // with this much, what is behind the view stays sharp too
constexpr ULONGLONG kLookMs = 5000;
constexpr int32_t kMostTextures = 200000;

struct Texture {
    uintptr_t asset;
    uint8_t pad0[0x0c];
    int32_t size[15];  // bytes with that many steps
    uint8_t pad1[4];
    int32_t resident, requested, least, most;  // steps
    uint8_t pad2[0x14];
    int32_t wanted;                             // for what is in sight
    uint8_t pad3[0xd0 - 0x7c];
};
static_assert(sizeof(Texture) == 0xd0 && offsetof(Texture, resident) == 0x54 && offsetof(Texture, most) == 0x60 &&
              offsetof(Texture, wanted) == 0x78);

uintptr_t manager() {
    const uintptr_t all = at<uintptr_t>(off::kStreamingManager);
    return all ? field<uintptr_t>(all, off::kTextureManager) : 0;
}

template <typename Fn>
void each(Fn&& fn) {
    const uintptr_t m = manager();
    if (!m) return;
    const auto* data = field<const Texture*>(m, off::kStreamedTextures);
    const int32_t count = field<int32_t>(m, off::kStreamedTextures + 8);
    if (!data || count <= 0 || count > kMostTextures) return;
    for (int32_t i = 0; i < count; ++i) fn(data[i]);
}

// A console variable's value, as the game thread and the render thread read it.
struct Value {
    uintptr_t ref;
    int32_t before = 0;
    void put(int32_t v) {
        int32_t* const p = at<int32_t*>(ref);
        if (!p) return;
        before = p[0];
        p[0] = p[1] = v;
    }
    void put_back() const {
        int32_t* const p = at<int32_t*>(ref);
        if (p) p[0] = p[1] = before;
    }
};
Value g_frames{off::kStreamingFramesRef}, g_temporary{off::kStreamingTemporaryRef};
bool g_hurry = false;

// IConsoleVariable::Set, over what the settings menu sets.
void set(uintptr_t variable, int value) {
    const uintptr_t v = at<uintptr_t>(variable);
    if (!v) return;
    constexpr uint32_t kByCode = 0x08000000;
    const std::wstring text = std::to_wstring(value);
    field<void(__fastcall*)(uintptr_t, const wchar_t*, uint32_t)>(field<uintptr_t>(v, 0), off::kVtVariableSet)(v, text.c_str(), kByCode);
}

}  // namespace

void hurry(bool on) {
    if (g_hurry == on) return;
    g_hurry = on;
    if (on) {
        const int32_t* const temporary = at<int32_t*>(off::kStreamingTemporaryRef);
        g_frames.put(kFramesInHaste);
        g_temporary.put(std::max(kTemporaryInHaste, temporary ? temporary[0] : 0));
    } else {
        g_frames.put_back();
        g_temporary.put_back();
    }
}

void go_on() {
    if (const uintptr_t m = manager()) field<void(__fastcall*)(uintptr_t, bool)>(field<uintptr_t>(m, 0), off::kVtPauseTextures)(m, false);
}

int coarse() {
    int n = 0;
    each([&n](const Texture& t) {
        const int32_t lacks = std::min(t.wanted, t.most) - t.resident;
        if (lacks > 0) n += lacks > 1 ? 3 : 1;
    });
    return n;
}

int pool_for(int budget, int used, int resident, int games) {
    if (budget <= 0) return games;
    const int half = (budget - (used - resident)) / 2;
    return std::max(games, std::min(half, kMostPool) / kStep * kStep);
}

void fit_pool() {
    static ULONGLONG next = 0;
    static int games = 0, ours = 0;
    const ULONGLONG now = GetTickCount64();
    if (now < next) return;
    next = now + kLookMs;
    const overlay::VideoMemory card = overlay::video_memory();
    const int32_t* const pool = at<int32_t*>(off::kStreamingPoolRef);
    if (!pool || card.budget <= 0) return;
    if (pool[0] != ours) games = pool[0];  // the settings menu has chosen another one
    if (games <= 0) return;                // no limit
    long long bytes = 0;
    each([&bytes](const Texture& t) {
        if (t.resident > 0 && t.resident <= 15) bytes += t.size[t.resident - 1];
    });
    const int fits = pool_for(card.budget, card.used, static_cast<int>(bytes >> 20), games);
    if (std::abs(fits - pool[0]) < kWorthIt && fits != games) return;
    if (fits == pool[0]) return;
    SLOG("streamer: %d MB for textures, the game's %d; the card has %d for the game, %d are used", fits, games, card.budget, card.used);
    set(off::kStreamingPool, fits);
    ours = pool[0];
    if (fits >= kRoomToTurn) set(off::kStreamingHiddenScale, 1);
}

}  // namespace sampde::streamer
