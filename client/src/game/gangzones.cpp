#include "game/gangzones.h"

#include <windows.h>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"
#include "net/messages.h"

namespace sampde::gangzones {
namespace {

namespace msg = net::msg;

Zones g_zones;
ue::Ref g_paint;  // the areas' material with its own alpha instead of 0.6 of it

uintptr_t radar() {
    const uintptr_t game = mem::at<uintptr_t>(off::kGameInstance);
    return game ? mem::field<uintptr_t>(game, off::kGameRadar) : 0;
}

// The gangs' territories of the story are off here (its gang wars never begin), so the list is empty: ours go in. It is
// emptied when the radar draws; both may ask for it before that.
using OverlayFn = void(__fastcall*)(bool);
OverlayFn o_overlay = nullptr;
void __fastcall hk_overlay(bool in_menu) {
    o_overlay(in_menu);
    const uintptr_t r = g_zones.count() ? radar() : 0;
    if (!r) return;
    auto& list = mem::field<ue::Array<Area>>(r, off::kRadarAreas);
    if (list.count != 0) return;
    g_zones.each(g_zones.beat(GetTickCount64()), [&](const Area& area) {
        if (++list.count > list.room) mem::fn<void(__fastcall*)(void*)>(off::kFnGrowAreas)(&list);
        list.data[list.count - 1] = area;
    });
}

uintptr_t own_paint(uintptr_t r) {
    if (g_paint.object && ue::there(g_paint)) return g_paint.object;
    g_paint = {};
    struct {
        int32_t index, pad;
        uintptr_t source;
        ue::Name name;
        uintptr_t out;
    } make{0, 0, mem::field<uintptr_t>(r, off::kRadarAreaPaint), {}, 0};
    const uintptr_t part = mem::field<uintptr_t>(r, off::kRadarAreaPart);
    if (!part || !make.source || !ue::call(part, "CreateDynamicMaterialInstance", &make, sizeof(make)) || !make.out) return 0;
    struct {
        ue::Name name;
        float rgba[4] = {1, 1, 1, 1};
    } mult;
    static_assert(sizeof(mult) == 24);
    if (!ue::make_name("ColorMult", mult.name) || !ue::call(make.out, "SetVectorParameterValue", &mult, sizeof(mult))) return 0;
    // Both see-through, so which one is painted first is open: the line of the route goes over the areas.
    int32_t later = 1;
    ue::call(mem::field<uintptr_t>(r, off::kRadarPathPart), "SetTranslucentSortPriority", &later, sizeof(later));
    g_paint = ue::ref_to(make.out);
    return make.out;
}

// The mesh of the areas, made anew when the list has changed. Each lies a little above the one before, the 60th as high
// as the marks: made for the story's, a server may have 1024.
constexpr float kRoom = 0.08f;  // between the lowest of them and the line of the route above
using AreasFn = bool(__fastcall*)(uintptr_t);
AreasFn o_areas = nullptr;
bool __fastcall hk_areas(uintptr_t r) {
    const int count = mem::field<ue::Array<Area>>(r, off::kRadarAreas).count;
    if (!g_zones.count() || count <= 0) return o_areas(r);
    const uintptr_t usual = mem::field<uintptr_t>(r, off::kRadarAreaPaint), own = own_paint(r);
    // For the colour-blind each gang has a pattern; what is no gang's gets the first of the list, the usual one again.
    uintptr_t* paints[3] = {&mem::field<uintptr_t>(r, off::kRadarAreaPaint)};
    int swapped = 1;
    for (const uintptr_t at : {off::kRadarAreaPatterns, off::kRadarAreaPatterns + 0x10}) {
        auto& patterns = mem::field<ue::Array<uintptr_t>>(r, at);
        if (patterns.count > 0 && patterns.data && patterns.data[0] == usual) paints[swapped++] = &patterns.data[0];
    }
    float& lift = mem::field<float>(r, off::kRadarAreaLift);
    const float usual_lift = lift;
    if (own)
        for (int i = 0; i < swapped; ++i) *paints[i] = own;
    lift = std::min(usual_lift, kRoom / static_cast<float>(count));
    const bool made = o_areas(r);
    lift = usual_lift;
    if (own)
        for (int i = 0; i < swapped; ++i) *paints[i] = usual;
    return made;
}

}  // namespace

bool install() {
    const bool grows = hooks::check("radar: room for the areas", &mem::at<uint8_t>(off::kFnGrowAreas), off::kSigGrowAreas);
    const bool drawn = hooks::attach("radar: the areas' mesh", &mem::at<uint8_t>(off::kFnRadarAreas), off::kSigRadarAreas,
                                     reinterpret_cast<void*>(&hk_areas), reinterpret_cast<void**>(&o_areas));
    const bool given = grows && drawn &&
                       hooks::attach("radar: the areas", &mem::at<uint8_t>(off::kFnTurfOverlay), off::kSigTurfOverlay,
                                     reinterpret_cast<void*>(&hk_overlay), reinterpret_cast<void**>(&o_overlay));
    SLOG("radar: gang zones %s", given ? "yes" : "no");
    return given;
}

bool on_rpc(uint8_t id, const net::BitStream& data) {
    net::BitStream in = data;
    switch (id) {
    case msg::GangZoneShow::kId: {
        msg::GangZoneShow m;
        if (m.read(in)) g_zones.show(m.id, m.min_x, m.min_y, m.max_x, m.max_y, m.colour);
        return true;
    }
    case msg::GangZoneHide::kId: {
        msg::GangZoneHide m;
        if (m.read(in)) g_zones.hide(m.id);
        return true;
    }
    case msg::GangZoneFlash::kId: {
        msg::GangZoneFlash m;
        if (m.read(in)) g_zones.flash(m.id, m.colour);
        return true;
    }
    case msg::GangZoneStop::kId: {
        msg::GangZoneStop m;
        if (m.read(in)) g_zones.stop(m.id);
        return true;
    }
    default:
        return false;
    }
}

void reset() { g_zones.clear(); }

}  // namespace sampde::gangzones
