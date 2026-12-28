#include "game/entrances.h"

#include <windows.h>

#include <set>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/orders.h"
#include "game/pool.h"
#include "log.h"

namespace sampde::entrances {
namespace {

constexpr ULONGLONG kEveryMs = 500;

bool g_off = false;
std::set<int32_t> g_closed;  // the slots we have closed
ULONGLONG g_next = 0;

uint16_t& flags_of(const pool::Pool* p, int32_t slot) {
    return *reinterpret_cast<uint16_t*>(p->objects + static_cast<size_t>(slot) * off::kEntranceSize + off::kEntranceFlags);
}

}  // namespace

void configure(const net::ServerInfo& server) {
    g_off = !server.interior_markers;
    g_next = 0;
}

void reset() {
    g_off = false;
    g_next = 0;
}

void update() {
    if (!g_off && g_closed.empty()) return;
    if (g_off) orders::clear_shop_without_entrances();
    const ULONGLONG now = GetTickCount64();
    if (now < g_next) return;
    g_next = now + kEveryMs;
    const pool::Pool* p = mem::at<pool::Pool*>(off::kEntrancePool);
    if (!p || !p->objects || !p->flags) return;
    if (!g_off) {
        for (const int32_t slot : g_closed) {
            if (slot < p->size && !(p->flags[slot] & 0x80)) flags_of(p, slot) |= off::kEntranceEnabled;
        }
        g_closed.clear();
        return;
    }
    const size_t before = g_closed.size();
    for (int32_t slot = 0; slot < p->size; ++slot) {
        if (p->flags[slot] & 0x80) continue;
        uint16_t& flags = flags_of(p, slot);
        if (!(flags & off::kEntranceEnabled)) continue;
        flags &= static_cast<uint16_t>(~off::kEntranceEnabled);
        g_closed.insert(slot);
    }
    if (g_closed.size() != before) SLOG("entrances: closed %d of the game's doors", static_cast<int>(g_closed.size()));
}

}  // namespace sampde::entrances
