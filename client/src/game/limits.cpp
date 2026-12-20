#include "game/limits.h"

#include <algorithm>
#include <cstring>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/pool.h"
#include "hooks.h"
#include "log.h"

namespace sampde::limits {
namespace {

using mem::at;
using mem::field;

constexpr int32_t kVehicleStructures = 256;  // one per loaded vehicle model, there are 212
constexpr uint32_t kMatrices = 0x4000;
constexpr int32_t kInteriors = 256;          // a server may use any number a byte holds

struct Grown {
    const char* name;
    uintptr_t pool;  // CPool**
    uintptr_t object_size;
    int32_t from, to;
};
constexpr Grown kGrown[] = {
    {"CEntryInfoNode", off::kEntryInfoPool, 0x28, 600, 0x10000},
    {"CPtrNodeDoubleLink", off::kPtrNodeDoublePool, 0x18, 7500, 0x10000},
    {"CObject", off::kObjectPool, 0x248, 1500, 10000},
};

// The game frees the arrays itself, so they come from its allocator (FMalloc).
uintptr_t allocator() {
    uintptr_t& a = at<uintptr_t>(off::kAllocator);
    if (!a) mem::fn<void(__fastcall*)()>(off::kFnCreateAllocator)();
    return a;
}

uint8_t* allocate(size_t size) {
    const uintptr_t a = allocator();
    using MallocFn = uint8_t*(__fastcall*)(uintptr_t self, size_t size, uint32_t alignment);
    return a ? field<MallocFn>(field<uintptr_t>(a, 0), off::kVtMalloc)(a, size, 0) : nullptr;
}

void release(uint8_t* memory) {
    const uintptr_t a = allocator();
    using FreeFn = void(__fastcall*)(uintptr_t self, void* memory);
    if (a) field<FreeFn>(field<uintptr_t>(a, 0), off::kVtFree)(a, memory);
}

// Gives an empty pool new arrays. False: no memory, the pool is as it was.
bool set_size(pool::Pool& p, uintptr_t object_size, int32_t count) {
    uint8_t* objects = allocate(object_size * static_cast<size_t>(count));
    uint8_t* flags = allocate(static_cast<size_t>(count));
    if (!objects || !flags) {
        if (objects) release(objects);
        if (flags) release(flags);
        return false;
    }
    memset(flags, 0x80, static_cast<size_t>(count));  // free
    p = {objects, flags, count, -1, true};
    return true;
}

using InitialiseFn = void(__fastcall*)();
using StructurePoolFn = pool::Pool*(__fastcall*)(pool::Pool* self);
InitialiseFn o_pools_initialise = nullptr;
StructurePoolFn o_structure_pool = nullptr;

void __fastcall hk_pools_initialise() {
    o_pools_initialise();
    for (const Grown& g : kGrown) {
        pool::Pool* p = at<pool::Pool*>(g.pool);
        if (!p || p->size != g.from || !p->owns_arrays || pool::free_slots(p) != g.from) {
            SLOG("limits: the pool of %s is not as expected, left as it is", g.name);
            continue;
        }
        const pool::Pool old = *p;
        if (!set_size(*p, g.object_size, g.to)) {
            SLOG("limits: no memory for %d x %s", g.to, g.name);
            continue;
        }
        release(old.objects);
        release(old.flags);
        SLOG("limits: %s %d -> %d", g.name, g.from, g.to);
    }
}

// The constructor of the pool for what the game keeps about every loaded vehicle model.
pool::Pool* __fastcall hk_structure_pool(pool::Pool* self) {
    if (!set_size(*self, off::kVehicleStructureSize, kVehicleStructures)) return o_structure_pool(self);
    SLOG("limits: room for %d vehicle models", kVehicleStructures);
    return self;
}

struct ZoneList {  // TArray
    uint8_t* data;
    int32_t count, room;
};

using WorldZonesFn = void(__fastcall*)(uintptr_t self, float seconds, const float* position, uint8_t all);
WorldZonesFn o_world_zones = nullptr;

// An interior the game has no zones for gets an empty list: as with any place of an interior outside its zones,
// nothing of the map is shown there.
void __fastcall hk_world_zones(uintptr_t self, float seconds, const float* position, uint8_t all) {
    ZoneList& zones = field<ZoneList>(self, off::kInteriorZones);
    if (zones.count >= 0 && zones.count < kInteriors && (zones.data || !zones.count)) {
        constexpr size_t kSize = sizeof(ZoneList);
        if (uint8_t* data = allocate(kInteriors * kSize)) {
            memset(data, 0, kInteriors * kSize);
            if (zones.count) memcpy(data, zones.data, static_cast<size_t>(zones.count) * kSize);
            if (zones.data) release(zones.data);
            SLOG("limits: interiors %d -> %d", zones.count, kInteriors);
            zones = {data, kInteriors, kInteriors};
        }
    }
    o_world_zones(self, seconds, position, all);
}

}  // namespace

void install() {
    hooks::attach("world zones", &at<uint8_t>(off::kFnWorldZones), off::kSigWorldZones,
                  reinterpret_cast<void*>(&hk_world_zones), reinterpret_cast<void**>(&o_world_zones));
    hooks::attach("CPools::Initialise", &at<uint8_t>(off::kFnPoolsInitialise), off::kSigPoolsInitialise,
                  reinterpret_cast<void*>(&hk_pools_initialise), reinterpret_cast<void**>(&o_pools_initialise));
    hooks::attach("CVehicleStructure pool", &at<uint8_t>(off::kFnVehicleStructurePool), off::kSigVehicleStructurePool,
                  reinterpret_cast<void*>(&hk_structure_pool), reinterpret_cast<void**>(&o_structure_pool));
    // The list of matrices is allocated inside a larger function: "mov edx, bytes" and "mov ecx, count". The
    // size goes first: with more memory than matrices nothing can go wrong.
    const uint32_t bytes = 8 + kMatrices * off::kMatrixSize;
    if (hooks::patch("matrix memory", &at<uint8_t>(off::kMatrixMemory), off::kSigMatrixMemory, &bytes, sizeof(bytes)))
        hooks::patch("matrix count", &at<uint8_t>(off::kMatrixCount), off::kSigMatrixCount, &kMatrices,
                     sizeof(kMatrices));
}

}  // namespace sampde::limits
