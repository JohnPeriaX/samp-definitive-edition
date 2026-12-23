#include "game/worldmap.h"

#include <windows.h>

#include <cmath>
#include <cstddef>
#include <cstring>
#include <vector>

#include "game/buildings.h"
#include "game/limits.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/outside.h"
#include "game/roomlight.h"
#include "game/roomsky.h"
#include "hooks.h"
#include "log.h"

namespace sampde::worldmap {
namespace {

using mem::field;

constexpr int32_t kInteriors = 256;  // a server may use any number a byte holds

// A room of an interior: one of the game's maps, and the box in which it is shown.
struct Room {
    int32_t map[2];        // FName
    float min[3], max[3];  // centimetres, Unreal's axes
    uint8_t valid, pad0[3];
    uint8_t own_light;     // 0: the game's light for interiors
    uint8_t loaded;
    uint8_t ours_too;      // ours, in what the game leaves empty: it has its own light, and gets some of the other as well
    uint8_t pad1;
    uintptr_t level;       // ULevelStreaming*
};
static_assert(sizeof(Room) == 0x30 && offsetof(Room, own_light) == 0x24 && offsetof(Room, level) == 0x28);

struct Rooms {  // TArray
    Room* data;
    int32_t count, room;
};

struct Table {  // TArray, by the number of the interior
    Rooms* data;
    int32_t count, room;
};

using StreamFn = void(__fastcall*)(uintptr_t map, float seconds, const float* at, uint8_t block);
StreamFn o_stream = nullptr;

// The game has 19 interiors. One it has no rooms for gets an empty list.
void widen(Table& table) {
    if (table.count < 0 || table.count >= kInteriors || (table.count && !table.data)) return;
    constexpr size_t kSize = kInteriors * sizeof(Rooms);
    auto* data = reinterpret_cast<Rooms*>(limits::allocate(kSize));
    if (!data) return;
    memset(data, 0, kSize);
    if (table.count) memcpy(data, table.data, static_cast<size_t>(table.count) * sizeof(Rooms));
    if (table.data) limits::release(reinterpret_cast<uint8_t*>(table.data));
    SLOG("worldmap: interiors %d -> %d", table.count, kInteriors);
    table = {data, kInteriors, kInteriors};
}

const Room* room_at(const Rooms& rooms, const float* at) {
    for (int32_t i = 0; i < rooms.count; ++i) {
        const Room& r = rooms.data[i];
        bool in = true;
        for (int k = 0; k < 3; ++k) in = in && at[k] > r.min[k] && at[k] < r.max[k];
        if (in) return &r;
    }
    return nullptr;
}

// The game loads its level with the light for interiors where a room has none of its own. Now all of them get it.
void light_them_all(const Rooms& rooms) {
    for (int32_t i = 0; i < rooms.count; ++i) {
        Room& r = rooms.data[i];
        if (!r.own_light) continue;
        r.own_light = 0;
        r.ours_too = 1;
    }
}

constexpr float kElsewhere = 5000.0f;       // centimetres: a move no camera makes between two frames
constexpr float kFarOff = 30000.0f;
constexpr ULONGLONG kMoveWithinMs = 400;    // the server's order for the place comes this soon after the interior's
constexpr int kInteriorWithinCalls = 3;     // ... and the interior's after the place's
constexpr float kRound = 100000.0f;         // the room made for a server's interior: this far each way
constexpr int32_t kInteriorWithSea = 5;     // the only one SA draws it in

struct {
    bool known = false;
    float at[3] = {};          // where the map was last streamed for
    int32_t area = 0;          // and the interior then
    ULONGLONG changed_at = 0;  // the interior is another since then, the place not yet
    int calls = 0;             // the place is another, the interior not yet
} g_last;

struct {
    int count = 0;      // the servers' interiors the player has been in
    bool now = false;   // it is in one
    bool lit = false;   // it is in one of the game's that has light of its own
    uintptr_t map = 0;
} g_visits;

float apart(const float* a, const float* b) {
    const float d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
}

// A server moves the player with two orders, the interior and the place, and they need not come in the same frame. The
// map for one without the other is wrong: the new interior at the old place, or the outside round the place of an
// interior. It is left as it is for that moment.
bool half_way(const float* at, int32_t area) {
    if (!g_last.known) return false;
    const float moved = apart(at, g_last.at);
    if (area != g_last.area) {
        g_last.calls = 0;
        const ULONGLONG now = GetTickCount64();
        if (!g_last.changed_at) g_last.changed_at = now;
        return moved < kElsewhere && now - g_last.changed_at < kMoveWithinMs;
    }
    g_last.changed_at = 0;
    if (moved > kFarOff && ++g_last.calls <= kInteriorWithinCalls) return true;
    g_last.calls = 0;
    return false;
}

void __fastcall hk_stream(uintptr_t map, float seconds, const float* at, uint8_t block) {
    static bool inside = false;  // it calls itself, through its start
    if (inside) {
        o_stream(map, seconds, at, block);
        return;
    }
    Table& table = field<Table>(map, off::kInteriorZones);
    widen(table);
    const int32_t area = mem::at<int32_t>(off::kCurrentArea);
    const bool ours = online::in_session() && field<uint8_t>(map, off::kWorldMapReady) != 0;
    if (ours && seconds > 0 && half_way(at, area)) return;

    Rooms before{};
    static std::vector<Room> rooms;
    const bool inside_one = ours && area > 0 && area < table.count;
    const Room* const games = inside_one ? room_at(table.data[area], at) : nullptr;
    const bool own = inside_one && !games;
    if (games) light_them_all(table.data[area]);
    if (inside_one) g_visits.lit = games && games->ours_too;
    if (own) {
        // A room of ours at the end of the interior's list, of no map: as in the game's own interiors, the outside is
        // hidden and stays loaded, and the light is the one for interiors.
        before = table.data[area];
        rooms.assign(before.data, before.data + before.count);
        Room r{};
        for (int k = 0; k < 3; ++k) r.min[k] = at[k] - kRound, r.max[k] = at[k] + kRound;
        r.valid = r.loaded = 1;
        rooms.push_back(r);
        table.data[area] = {rooms.data(), static_cast<int32_t>(rooms.size()), static_cast<int32_t>(rooms.size())};
        static int32_t told = 0;
        if (told != area) {
            told = area;
            SLOG("worldmap: interior %d at %.0f %.0f %.0f is none of the game's rooms", area, at[0] / 100, -at[1] / 100, at[2] / 100);
        }
    }
    inside = true;
    o_stream(map, seconds, at, block);
    inside = false;
    if (own) {
        if (before.count) memcpy(before.data, rooms.data(), static_cast<size_t>(before.count) * sizeof(Room));
        table.data[area] = before;
    }
    if (own && (!g_visits.now || area != g_last.area || apart(at, g_last.at) > kFarOff)) ++g_visits.count;
    g_visits.now = own;
    g_visits.map = map;
    g_last.known = ours;
    memcpy(g_last.at, at, sizeof(g_last.at));
    g_last.area = area;
    g_last.changed_at = 0;
    g_last.calls = 0;
}

// What the server has removed of a level goes before the first frame that shows it, and the light for rooms is right in it.
using AddFn = void(__fastcall*)(uintptr_t world, uintptr_t level, const void* transform, uint8_t limited);
using UpdateFn = void(__fastcall*)(uintptr_t world);
AddFn o_add = nullptr;
UpdateFn o_update = nullptr;
std::vector<uintptr_t> g_shown;  // levels to be seen from the next frame on

bool visible(uintptr_t level) { return level && (field<uint8_t>(level, off::kLevelFlags) & off::kLevelVisible); }

void __fastcall hk_add(uintptr_t world, uintptr_t level, const void* transform, uint8_t limited) {
    const bool before = visible(level);
    o_add(world, level, transform, limited);
    if (!before && visible(level)) g_shown.push_back(level);
}

void __fastcall hk_update(uintptr_t world) {
    o_update(world);
    if (g_shown.empty()) return;
    std::vector<uintptr_t> levels;
    levels.swap(g_shown);
    if (!online::in_session()) return;
    for (const uintptr_t level : levels) roomlight::shown(level);
    buildings::look_now();
}

}  // namespace

void update() {
    roomlight::update(g_visits.now ? g_visits.count : 0, g_visits.lit, g_visits.map);
    roomsky::update();
}

Interior interior() {
    const int32_t area = mem::at<int32_t>(off::kCurrentArea);
    if (!g_last.known || area <= 0 || area != g_last.area) return {};
    return {g_visits.map, area, area == kInteriorWithSea};
}

void install() {
    roomlight::install();
    roomsky::install();
    outside::install();
    hooks::attach("world zones", &mem::at<uint8_t>(off::kFnWorldZones), off::kSigWorldZones,
                  reinterpret_cast<void*>(&hk_stream), reinterpret_cast<void**>(&o_stream));
    hooks::attach("UWorld::AddToWorld", &mem::at<uint8_t>(off::kFnAddToWorld), off::kSigAddToWorld,
                  reinterpret_cast<void*>(&hk_add), reinterpret_cast<void**>(&o_add));
    hooks::attach("UWorld::UpdateLevelStreaming", &mem::at<uint8_t>(off::kFnUpdateLevelStreaming),
                  off::kSigUpdateLevelStreaming, reinterpret_cast<void*>(&hk_update), reinterpret_cast<void**>(&o_update));
}

}  // namespace sampde::worldmap
