#include "game/outside.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "game/limits.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "game/worldmap.h"
#include "hooks.h"
#include "log.h"

namespace sampde::outside {
namespace {

using mem::field;

// Unreal's TSet<FPrimitiveComponentId>: the parts a view leaves out.
struct Element {
    uint32_t id;
    int32_t next, bucket;
};
struct Set {
    Element* data;
    int32_t count, room;
    uint32_t used[4];  // a bit for each element, here for up to 128
    uint32_t* more_used;
    int32_t bits, bits_room;
    int32_t first_free, free;
    int32_t only_bucket, pad0;
    int32_t* buckets;
    int32_t bucket_count, pad1;
};
static_assert(sizeof(Set) == 0x50 && sizeof(Element) == 12);

struct List {  // a TArray
    uintptr_t data;
    int32_t count, room;
};

struct Piece {  // a map of the outside, the sea, or the copies of the town
    uintptr_t level;
    std::vector<uint32_t> ids;
    bool there;
    bool whole;  // read since all of it is there
};

std::vector<Piece> g_pieces;
size_t g_next = 0;
uintptr_t g_map = 0;
bool g_broken = false;

// The set as Unreal would make it of those ids, ready to be copied.
std::vector<Element> g_elements;
std::vector<uint32_t> g_used;
std::vector<int32_t> g_buckets;

uintptr_t g_primitive = 0;  // the class of what can be drawn
ue::ByClass<bool> g_drawable;

bool drawable(uintptr_t component) {
    return g_drawable.get(ue::class_of(component), [&] { return ue::is_a(component, g_primitive); });
}

void add(uintptr_t component, std::vector<uint32_t>& ids) {
    if (component && (field<uint8_t>(component, off::kComponentRegistered) & 1) && drawable(component))
        ids.push_back(field<uint32_t>(component, off::kComponentId));
}

// What of an actor can be drawn. `sea`: not the traces of bullets, which the sea's actor draws as well.
void take(uintptr_t actor, bool sea, std::vector<uint32_t>& ids) {
    const uintptr_t set = actor + off::kActorComponents;
    const uintptr_t data = field<uintptr_t>(set, 0);
    const int32_t count = field<int32_t>(set, 8);
    if (!data || count <= 0 || count > 4096) return;
    const uintptr_t more = field<uintptr_t>(set, offsetof(Set, more_used));
    const auto* used = reinterpret_cast<const uint32_t*>(more ? more : set + offsetof(Set, used));
    for (int32_t i = 0; i < count; ++i) {
        if (!(used[i >> 5] >> (i & 31) & 1)) continue;
        const uintptr_t c = field<uintptr_t>(data, static_cast<uintptr_t>(i) * off::kComponentElement);
        if (c && sea && ue::name_of(c) == "BulletTraceMesh") continue;
        add(c, ids);
    }
}

void read(uintptr_t level, std::vector<uint32_t>& ids) {
    const List actors = field<List>(level, off::kLevelActors);
    for (int32_t i = 0; i < actors.count; ++i)
        if (const uintptr_t actor = field<uintptr_t>(actors.data, static_cast<uintptr_t>(i) * 8)) take(actor, false, ids);
}

// The sea is one actor of the map that is always there.
ue::Ref g_sea;

void read_sea(uintptr_t map, std::vector<uint32_t>& ids) {
    if (!g_sea.object || !ue::there(g_sea)) {
        g_sea = {};
        const uintptr_t settings = field<uintptr_t>(map, off::kWorldMapSettings);
        const uintptr_t level = settings ? ue::outer_of(settings) : 0;
        if (!level) return;
        const List actors = field<List>(level, off::kLevelActors);
        for (int32_t i = 0; i < actors.count && !g_sea.object; ++i) {
            const uintptr_t actor = field<uintptr_t>(actors.data, static_cast<uintptr_t>(i) * 8);
            if (actor && ue::name_of(ue::class_of(actor)) == "BP_Water_Base_C") g_sea = ue::ref_to(actor);
        }
    }
    if (g_sea.object) take(g_sea.object, true, ids);
}

enum class What { kSection, kQuarter, kPart };

template <typename Fn>
void walk(uintptr_t map, Fn&& fn) {
    const List sections = field<List>(map, off::kMapSections);
    for (int32_t s = 0; s < sections.count; ++s) {
        const uintptr_t section = sections.data + static_cast<uintptr_t>(s) * off::kMapSectionSize;
        fn(What::kSection, section);
        const List quarters = field<List>(section, off::kSectionQuarters);
        for (int32_t q = 0; q < quarters.count; ++q) {
            const uintptr_t quarter = quarters.data + static_cast<uintptr_t>(q) * off::kMapQuarterSize;
            fn(What::kQuarter, quarter);
            const List parts = field<List>(quarter, off::kQuarterParts);
            for (int32_t p = 0; p < parts.count; ++p)
                fn(What::kPart, parts.data + static_cast<uintptr_t>(p) * off::kMapPartSize);
        }
    }
}

template <typename Fn>
void each_level(uintptr_t map, Fn&& fn) {
    walk(map, [&](What what, uintptr_t at) {
        if (what == What::kSection) return;
        const uintptr_t streaming = field<uintptr_t>(at, what == What::kQuarter ? off::kQuarterStreaming : off::kPartStreaming);
        const uintptr_t loaded = streaming ? field<uintptr_t>(streaming, off::kStreamingLevel) : 0;
        if (loaded) fn(loaded);
    });
}

// The copies are parts of no map that comes and goes. On the way into an interior the game takes only the first of many
// steps in which it fades them out: from then on the roofs of the town would lie on the floor of a server's room, with
// small holes all over.
void read_copies(uintptr_t map, std::vector<uint32_t>& ids) {
    walk(map, [&](What what, uintptr_t at) {
        const auto all = [&](const auto& copies) {
            for (const uintptr_t c : copies) add(field<uintptr_t>(at, c), ids);
        };
        if (what == What::kSection) all(off::kSectionCopies);
        else if (what == What::kQuarter) all(off::kQuarterCopies);
        else all(off::kPartCopies);
    });
}

void build() {
    g_elements.clear();
    for (const Piece& p : g_pieces)
        for (const uint32_t id : p.ids) g_elements.push_back({id, -1, 0});
    const auto count = static_cast<int32_t>(g_elements.size());
    int32_t buckets = 16;
    while (buckets < count / 2 + 8) buckets *= 2;
    g_buckets.assign(static_cast<size_t>(buckets), -1);
    for (int32_t i = 0; i < count; ++i) {
        Element& e = g_elements[static_cast<size_t>(i)];
        e.bucket = static_cast<int32_t>(e.id & static_cast<uint32_t>(buckets - 1));
        int32_t& first = g_buckets[static_cast<size_t>(e.bucket)];
        e.next = first;
        first = i;
    }
    g_used.assign(std::max<size_t>(4, (g_elements.size() + 31) / 32), 0);
    for (int32_t i = 0; i < count; ++i) g_used[static_cast<size_t>(i >> 5)] |= 1u << (i & 31);
}

constexpr uintptr_t kSea = 1, kCopies = 2;  // in the place of a level

void look(const worldmap::Interior& room) {
    if (room.map != g_map) {
        g_pieces.clear();
        g_map = room.map;
    }
    bool changed = false;
    for (Piece& p : g_pieces) p.there = false;
    const auto known = [&](uintptr_t level) -> Piece* {
        for (Piece& p : g_pieces)
            if (p.level == level) return p.there = true, &p;
        return nullptr;
    };
    const auto again = [&](Piece& p) {
        static std::vector<uint32_t> ids;
        ids.clear();
        if (p.level == kSea) read_sea(room.map, ids);
        else if (p.level == kCopies) read_copies(room.map, ids);
        else read(p.level, ids);
        if (ids != p.ids) {
            p.ids = ids;
            changed = true;
        }
    };
    const auto now = [&](uintptr_t level, bool whole) {
        Piece* p = known(level);
        if (p && p->whole) return;
        if (!p) {
            g_pieces.push_back({level, {}, true, false});
            p = &g_pieces.back();
            changed = true;
        }
        again(*p);
        p->whole = whole;
    };
    each_level(room.map, [&](uintptr_t level) { now(level, field<uint8_t>(level, off::kLevelFlags) & off::kLevelVisible); });
    if (!room.sea) now(kSea, true);
    now(kCopies, false);  // again for every picture
    const size_t before = g_pieces.size();
    std::erase_if(g_pieces, [](const Piece& p) { return !p.there; });
    changed = changed || before != g_pieces.size();
    // Things come and go in a map as well, the grass above all: one of them is read again every frame.
    if (!g_pieces.empty()) again(g_pieces[g_next++ % g_pieces.size()]);
    if (changed) build();
}

using HiddenFn = void(__fastcall*)(uintptr_t controller, const float* at, Set* out);
using AddFn = int32_t*(__fastcall*)(Set* set, int32_t* slot, const uint32_t* id);
HiddenFn o_hidden = nullptr;

template <typename T>
T* copy_of(const std::vector<T>& from) {
    const size_t size = from.size() * sizeof(T);
    auto* p = reinterpret_cast<T*>(limits::allocate(size));
    if (p) memcpy(p, from.data(), size);
    return p;
}

void hide(Set& out) {
    if (g_elements.empty()) return;
    if (out.data || out.count || out.more_used || out.buckets) {  // the game hides something of its own
        int32_t slot = 0;
        for (const Element& e : g_elements) mem::fn<AddFn>(off::kFnHideInView)(&out, &slot, &e.id);
        return;
    }
    Element* data = copy_of(g_elements);
    int32_t* buckets = copy_of(g_buckets);
    uint32_t* used = g_used.size() > 4 ? copy_of(g_used) : nullptr;
    if (!data || !buckets || (g_used.size() > 4 && !used)) {
        for (void* p : {static_cast<void*>(data), static_cast<void*>(buckets), static_cast<void*>(used)})
            if (p) limits::release(static_cast<uint8_t*>(p));
        return;
    }
    out.data = data;
    out.count = out.room = static_cast<int32_t>(g_elements.size());
    if (!used) memcpy(out.used, g_used.data(), sizeof(out.used));
    out.more_used = used;
    out.bits = out.count;
    out.bits_room = static_cast<int32_t>(g_used.size() * 32);
    out.first_free = -1;
    out.free = 0;
    out.buckets = buckets;
    out.bucket_count = static_cast<int32_t>(g_buckets.size());
}

void work(Set& out) {
    const worldmap::Interior room = worldmap::interior();
    static bool hidden = false;
    if (!room.map) {
        g_pieces.clear();
        hidden = false;
        return;
    }
    if (!g_primitive) g_primitive = ue::find_class("PrimitiveComponent");
    if (!g_primitive) return;
    look(room);
    hide(out);
    if (!hidden) SLOG("outside: not to be seen from interior %d, %zu parts of %zu maps", room.number, g_elements.size(), g_pieces.size());
    hidden = true;
}

void __fastcall hk_hidden(uintptr_t controller, const float* at, Set* out) {
    o_hidden(controller, at, out);
    if (g_broken || !out) return;
    __try {
        work(*out);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_broken = true;
        SLOG("outside: a fault, the outside stays in view");
    }
}

}  // namespace

void each_part(uintptr_t map, const std::function<void(uintptr_t part)>& fn) {
    walk(map, [&fn](What what, uintptr_t at) {
        if (what == What::kPart) fn(at);
    });
}

void install() {
    if (!hooks::check("a view's hidden parts", &mem::at<uint8_t>(off::kFnHideInView), off::kSigHideInView)) return;
    hooks::attach("APlayerController::BuildHiddenComponentList", &mem::at<uint8_t>(off::kFnHiddenParts), off::kSigHiddenParts,
                  reinterpret_cast<void*>(&hk_hidden), reinterpret_cast<void**>(&o_hidden));
}

}  // namespace sampde::outside
