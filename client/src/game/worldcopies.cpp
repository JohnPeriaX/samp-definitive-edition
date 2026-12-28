#include "game/worldcopies.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"

namespace sampde::worldcopies {
namespace {

using mem::field;

constexpr float kNear = 6500.0f;       // centimetres. Right after a jump the game asks for a part within 100 m of a point
                                       // up to 30 m ahead
constexpr ULONGLONG kLongMs = 700;     // that long no part is late
constexpr ULONGLONG kFetchMs = 2000, kScanMs = 100;
constexpr size_t kMostFetched = 24;
constexpr int kMostCured = 40;
constexpr ULONGLONG kTellMs[] = {1000, 3000, 6000, 10000, 20000};

struct List {  // TArray
    uintptr_t data;
    int32_t count, room;
};

template <class F>
void each(uintptr_t object, uintptr_t offset, uintptr_t size, F&& fn) {
    const List l = field<List>(object, offset);
    for (int32_t i = 0; l.data && i < l.count; ++i) fn(l.data + static_cast<uintptr_t>(i) * size);
}

float box_away(const float* box, const float* at) {
    float sum = 0;
    for (int k = 0; k < 3; ++k) {
        const float d = std::max({box[k] - at[k], at[k] - box[3 + k], 0.0f});
        sum += d * d;
    }
    return std::sqrt(sum);
}

// How far a part is, by the boxes the game itself goes by; one without any is measured by its quarter's there, and not here.
float part_away(uintptr_t part, const float* at) {
    float best = 1e9f;
    bool any = false;
    each(part, off::kPartBoxes, off::kBoxSize, [&](uintptr_t box) {
        if (!field<uint8_t>(box, off::kBoxValid)) return;
        any = true;
        best = std::min(best, box_away(reinterpret_cast<const float*>(box), at));
    });
    if (!any && field<List>(part, off::kPartBoxes).count == 0 && field<uint8_t>(part, off::kPartBox + off::kBoxValid))
        best = box_away(&field<float>(part, off::kPartBox), at);
    return best;
}

struct Copy {  // a far copy that is ordered and has not come: the pointer to its component, and the path of its mesh
    uintptr_t slot, path;
};

// Those of the quarters of a section, which have to be there before the section's own copy goes, and those of the parts
// of one quarter, before the quarter's goes.
std::vector<Copy> missing(uintptr_t section, uintptr_t its_quarter) {
    std::vector<Copy> out;
    const auto look = [&](uintptr_t whole, const off::FarCopy& c) {
        const uintptr_t component = field<uintptr_t>(whole, c.slot);
        if (component && !field<uintptr_t>(component, off::kUeStaticMesh)) out.push_back({whole + c.slot, whole + c.path});
    };
    each(section, off::kSectionQuarters, off::kMapQuarterSize, [&](uintptr_t quarter) {
        for (const auto& c : off::kQuarterFar) look(quarter, c);
    });
    each(its_quarter, off::kQuarterParts, off::kMapPartSize, [&](uintptr_t part) {
        for (const auto& c : off::kPartFar) look(part, c);
    });
    return out;
}

uintptr_t loaded(uintptr_t path) { return mem::fn<uintptr_t(__fastcall*)(uintptr_t)>(off::kFnResolvePath)(path); }
bool same_path(uintptr_t a, uintptr_t b) { return mem::fn<bool(__fastcall*)(uintptr_t, uintptr_t)>(off::kFnSamePath)(a, b); }
std::string name(uintptr_t at) { return ue::text_of(field<ue::Name>(at, 0)); }

bool g_ready = false;
struct {
    uintptr_t quarter = 0;  // the player stands at it, and the part at hand is not there
    ULONGLONG since = 0, next = 0, look = 0, scan = 0;  // late from `next` on
    size_t told = 0;
    int cured = 0;
    std::vector<int32_t> fetched;  // by the names of their paths
} g_late;

// The order the game holds for open although all of it is there: its answer once more.
int answer_again(uintptr_t map) {
    const uintptr_t processor = mem::at<uintptr_t>(off::kGameInstance), target = map + off::kMapAsTarget;
    int n = 0;
    for (int32_t i = 0; i < field<List>(processor, off::kAssetOrders).count; ++i) {
        const uintptr_t order = field<List>(processor, off::kAssetOrders).data + static_cast<uintptr_t>(i) * off::kAssetOrderSize;
        const List paths = field<List>(order, off::kOrderPaths);
        if (field<uintptr_t>(order, off::kOrderTarget) != target || field<int32_t>(order, 8) || paths.count <= 0) continue;
        bool all = true;
        for (int32_t k = 0; k < paths.count; ++k) all = all && loaded(paths.data + static_cast<uintptr_t>(k) * off::kPathSize);
        if (!all) continue;
        ++n;
        SLOG("map: the answer to the order for %d far copies was lost: given again", paths.count);
        mem::fn<void(__fastcall*)(uintptr_t, int32_t, uintptr_t)>(off::kFnAssetsLoaded)(processor, field<int32_t>(order, off::kOrderId), target);
    }
    return n;
}

// A component without a mesh that no order will bring one for: without the component the game asks anew.
int ask_anew(uintptr_t map, const std::vector<Copy>& copies) {
    const uintptr_t processor = mem::at<uintptr_t>(off::kGameInstance), target = map + off::kMapAsTarget;
    int n = 0;
    for (const Copy& c : copies) {
        const uintptr_t component = field<uintptr_t>(c.slot, 0);
        if (!component) continue;
        bool ordered = false;
        each(processor, off::kAssetOrders, off::kAssetOrderSize, [&](uintptr_t order) {
            if (field<uintptr_t>(order, off::kOrderTarget) != target) return;
            each(order, off::kOrderPaths, off::kPathSize, [&](uintptr_t path) { ordered = ordered || same_path(path, c.path); });
        });
        if (ordered) continue;
        ++n;
        const uintptr_t destroy = field<uintptr_t>(field<uintptr_t>(component, 0), off::kVtDestroyComponent);
        reinterpret_cast<void(__fastcall*)(uintptr_t, uint8_t)>(destroy)(component, 0);
        field<uintptr_t>(c.slot, 0) = 0;
        field<float>(c.slot, off::kFarSeen) = 0;
    }
    if (n) SLOG("map: %d far copies wait for an order that nobody has given: asked for anew", n);
    return n;
}

// None of the two, and still not there: loaded at once, one in a turn. False = there is nothing to load.
bool fetch(const std::vector<Copy>& copies) {
    for (const Copy& c : copies) {
        const int32_t which = field<int32_t>(c.path, 0);
        if (loaded(c.path) || std::find(g_late.fetched.begin(), g_late.fetched.end(), which) != g_late.fetched.end()) continue;
        g_late.fetched.push_back(which);
        const ULONGLONG begun = GetTickCount64();
        const std::string path = name(c.path);
        const bool there = ue::asset(path) != 0;
        SLOG("map: %s does not come: loaded at once in %llu ms%s", path.c_str(), GetTickCount64() - begun, there ? "" : ", in vain");
        return true;
    }
    return false;
}

void tell(uintptr_t map, uintptr_t section, uintptr_t quarter, uintptr_t part, const float* at, ULONGLONG waited, const std::vector<Copy>& copies) {
    const auto seen = [](uintptr_t whole, uintptr_t slot) { return static_cast<double>(field<float>(whole, slot + off::kFarSeen)); };
    const auto here = std::count_if(copies.begin(), copies.end(), [](const Copy& c) { return loaded(c.path) != 0; });
    int open = 0;
    each(mem::at<uintptr_t>(off::kGameInstance), off::kAssetOrders, off::kAssetOrderSize, [&](uintptr_t order) { open += field<int32_t>(order, 8) == 0; });
    SLOG("map: %s, %.0f m away, is not there for %.1f s: asked %d, factor %.2f; copies: section %s %.2f, quarter %s %.2f, %zu far ones missing, "
         "%d of them loaded; %d orders open",
         name(part).c_str(), static_cast<double>(part_away(part, at) / 100), static_cast<double>(waited) / 1000, field<uint8_t>(part, off::kPartAsked),
         static_cast<double>(field<float>(map, off::kMapFactor)), name(section).c_str(), seen(section, off::kSectionCopies[0]), name(quarter).c_str(),
         seen(quarter, off::kQuarterCopies[0]), copies.size(), static_cast<int>(here), open);
}

}  // namespace

void install() {
    g_ready = hooks::check("the game's orders for assets: loaded", &mem::at<uint8_t>(off::kFnAssetsLoaded), off::kSigAssetsLoaded) &&
              hooks::check("FSoftObjectPath::ResolveObject", &mem::at<uint8_t>(off::kFnResolvePath), off::kSigResolvePath) &&
              hooks::check("FSoftObjectPath ==", &mem::at<uint8_t>(off::kFnSamePath), off::kSigSamePath);
}

int not_asked(uintptr_t map, const float* at) {
    int n = 0;
    each(map, off::kMapSections, off::kMapSectionSize, [&](uintptr_t section) {
        each(section, off::kSectionQuarters, off::kMapQuarterSize, [&](uintptr_t quarter) {
            each(quarter, off::kQuarterParts, off::kMapPartSize, [&](uintptr_t part) {
                n += !field<uint8_t>(part, off::kPartAsked) && !field<uint8_t>(part, off::kPartThere) && part_away(part, at) < kNear;
            });
        });
    });
    return n;
}

void update(uintptr_t map, const float* at) {
    const ULONGLONG now = GetTickCount64();
    if (!g_ready || now < g_late.scan) return;
    if (!g_late.quarter || now - g_late.since < kFetchMs) g_late.scan = now + kScanMs;
    uintptr_t late = 0, its_quarter = 0, its_section = 0;
    float least = kNear;
    each(map, off::kMapSections, off::kMapSectionSize, [&](uintptr_t section) {
        each(section, off::kSectionQuarters, off::kMapQuarterSize, [&](uintptr_t quarter) {
            each(quarter, off::kQuarterParts, off::kMapPartSize, [&](uintptr_t part) {
                if (field<uint8_t>(part, off::kPartThere)) return;
                const float away = part_away(part, at);
                if (away >= least) return;
                least = away;
                late = part, its_quarter = quarter, its_section = section;
            });
        });
    });
    if (its_quarter != g_late.quarter) {
        if (g_late.quarter && g_late.told) SLOG("map: that part is there or far away after %.1f s", static_cast<double>(now - g_late.since) / 1000);
        g_late = {its_quarter, now, now + kLongMs, 0, now + kScanMs, 0, 0, {}};
        return;
    }
    if (!late || now < g_late.next) return;
    const std::vector<Copy> copies = missing(its_section, its_quarter);
    const ULONGLONG waited = now - g_late.since;
    if (waited >= kFetchMs && g_late.fetched.size() < kMostFetched && fetch(copies)) g_late.look = now;
    if (now < g_late.look) return;
    g_late.look = now + kLongMs;
    if (g_late.told < std::size(kTellMs) && waited >= kTellMs[g_late.told]) {
        ++g_late.told;
        tell(map, its_section, its_quarter, late, at, waited, copies);
    }
    if (!copies.empty() && g_late.cured < kMostCured) g_late.cured += answer_again(map) + ask_anew(map, copies);
}

void forget() { g_late = {}; }

}  // namespace sampde::worldcopies
