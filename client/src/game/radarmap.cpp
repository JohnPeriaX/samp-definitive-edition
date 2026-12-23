#include "game/radarmap.h"

#include <algorithm>
#include <cmath>

#include "game/car.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/radar.h"
#include "game/ue.h"
#include "game/vehicles.h"
#include "hooks.h"
#include "log.h"

namespace sampde::radarmap {
namespace {

// SA draws an empty vehicle's square faint (alpha 0x40): a black one of size 2 around one of size 1 in its colour, so
// on the radar one sees a small dot. The DE's sprites ignore alpha, so here only that dot is drawn, opaque: 0.3 of the
// DE's square, 13 px on its 240 px radar at 1080p. The user: 0.33 (15 px) big, 0.16 (7 px) not seen at all, 0.25
// (11 px) to be bigger, easier to see. On the map of the menu 0.3 is 7 px, so there it has twice that.
constexpr float kScannedSquare = 0.3f, kScannedSquareOnMap = 0.6f;

using SpriteFn = void(__fastcall*)(void*, const void*, const float*, const uint8_t*, float, float, uint8_t, uint8_t,
                                   const void*, const void*);
SpriteFn o_sprite = nullptr;

float& of_mark(uintptr_t marks, int index, uintptr_t field) {
    return mem::field<float>(marks, static_cast<uintptr_t>(index) * off::kRadarMarkSize + field);
}

// Whether this is the mark of the server's checkpoint: by its place, all the radar gets of a blip.
bool is_goal(const float* at) {
    ped::Vec3 goal;
    return at && radar::goal(goal) && std::fabs(at[0] - goal.x * 100.0f) < 5.0f && std::fabs(at[1] + goal.y * 100.0f) < 5.0f &&
           std::fabs(at[2] - goal.z * 100.0f) < 5.0f;
}

void __fastcall hk_sprite(void* radar, const void* sprite, const float* at, const uint8_t* bgra, float turn, float size,
                          uint8_t a7, uint8_t a8, const void* a9, const void* a10) {
    const bool map = static_cast<const uint8_t*>(radar)[off::kRadarIsMap] != 0;
    if (bgra && bgra[0] == ((kScannedColour >> 8) & 0xFF) && bgra[1] == ((kScannedColour >> 16) & 0xFF) &&
        bgra[2] == (kScannedColour >> 24))
        size = map ? kScannedSquareOnMap : kScannedSquare;
    if (map || !is_goal(at)) return o_sprite(radar, sprite, at, bgra, turn, size, a7, a8, a9, a10);

    // The round radar keeps 50 marks and lets the one farthest away go: in a crowd that was the checkpoint, which one
    // is looking for at its edge. It takes the least one's place, stays, and lies over the others there.
    auto& marks = mem::field<ue::Array<uint8_t>>(reinterpret_cast<uintptr_t>(radar), off::kRadarMarks);
    const int before = marks.count;
    int least = -1;
    float kept = 0.0f;
    if (before >= off::kRadarMostMarks) {
        const uintptr_t all = reinterpret_cast<uintptr_t>(marks.data);
        for (int i = 0; i < before; ++i)
            if (least < 0 || of_mark(all, i, off::kRadarMarkWeight) < of_mark(all, least, off::kRadarMarkWeight)) least = i;
        kept = of_mark(all, least, off::kRadarMarkWeight);
        of_mark(all, least, off::kRadarMarkWeight) = -1.0f;
    }
    o_sprite(radar, sprite, at, bgra, turn, size, a7, a8, a9, a10);
    const uintptr_t all = reinterpret_cast<uintptr_t>(marks.data);
    if (least >= 0 && of_mark(all, least, off::kRadarMarkWeight) == -1.0f) {
        of_mark(all, least, off::kRadarMarkWeight) = kept;  // it did not go in
        return;
    }
    const int mine = marks.count > before ? marks.count - 1 : least;
    if (mine < 0) return;
    of_mark(all, mine, off::kRadarMarkWeight) = 1e30f;
    of_mark(all, mine, off::kRadarMarkDistance) = 1.0f;
}

// The scale of the map follows the speed of the vehicle our player sits in: 180 m around up to 0.3, 350 m from 0.9. A
// passenger's vehicle has its speed changed by every packet of the driver and by the physics in between, and the whole
// map jumped with it. SA-MP has the game see no speed then (samp.dll 0x9fce0, FindPlayerSpeed; inlined here), so its
// scale stands still. Here it goes along evenly with the speed the driver tells.
constexpr float kEvenTicks = 25.0f;  // of 1/50 s
using DrawMapFn = void(__fastcall*)();
DrawMapFn o_draw_map = nullptr;

void __fastcall hk_draw_map() {
    static uintptr_t of = 0;
    static float even = 0.0f;
    const uintptr_t me = ped::local(), vehicle = me ? ped::vehicle(me) : 0;
    if (!vehicle || mem::field<uintptr_t>(vehicle, off::kVehicleDriver) == me) {
        of = 0;
        return o_draw_map();
    }
    ped::Vec3& speed = mem::field<ped::Vec3>(vehicle, off::kPhysicalSpeed);
    const ped::Vec3 own = speed;
    float now = vehicles::told_speed(vehicle);
    if (now < 0.0f) now = std::sqrt(own.x * own.x + own.y * own.y + own.z * own.z);
    const float ticks = std::clamp(mem::at<float>(off::kTimeStep), 0.0f, 5.0f);
    even = of == vehicle ? even + (now - even) * (1.0f - std::exp(-ticks / kEvenTicks)) : now;
    of = vehicle;
    speed = {even, 0.0f, 0.0f};
    o_draw_map();
    speed = own;
}

// No artificial horizon in a helicopter, see offsets.h. One left from a plane is taken away: a server can put the
// player from the one straight into the other.
using HorizonFn = void(__fastcall*)(uintptr_t radar, const void* texture, float roll, float pitch);
using ClearHorizonFn = void(__fastcall*)(uintptr_t);
HorizonFn o_horizon = nullptr;
bool g_can_clear = false;

void __fastcall hk_horizon(uintptr_t radar, const void* texture, float roll, float pitch) {
    static bool shown = false;
    const uintptr_t me = ped::local(), vehicle = me ? ped::vehicle(me) : 0;
    if (!vehicle || car::kind(vehicle) != car::Kind::Heli) {
        shown = true;
        return o_horizon(radar, texture, roll, pitch);
    }
    const uintptr_t drawn = mem::field<uintptr_t>(radar, off::kRadarHorizon);
    if (shown && g_can_clear && drawn) mem::fn<ClearHorizonFn>(off::kFnClearHorizon)(drawn);
    shown = false;
}

}  // namespace

bool install() {
    // Small faint squares for SA-MP's empty vehicles, as SA draws a blip of size 1 (see offsets.h).
    const bool small = hooks::patch("radar: SA's sizes of the squares", &mem::at<uint8_t>(off::kRadarTraceSize),
                                    off::kSigRadarTraceSize, off::kRadarTraceSizeOwn, 18);
    const bool faint = hooks::patch("radar: the squares' alpha", &mem::at<uint8_t>(off::kRadarTraceAlpha),
                                    off::kSigRadarTraceAlpha, off::kRadarTraceAlphaOwn, 5);
    const bool sized = hooks::attach("radar: sprites", &mem::at<uint8_t>(off::kFnRadarSprite), off::kSigRadarSprite,
                                     reinterpret_cast<void*>(&hk_sprite), reinterpret_cast<void**>(&o_sprite));
    const bool edge = hooks::patch("radar: squares at the edge", &mem::at<uint8_t>(off::kRadarSquareShort),
                                   off::kSigRadarSquareShort, off::kRadarSquareShortOwn, 3);
    const bool inside = hooks::patch("radar: in interiors (area)", &mem::at<uint8_t>(off::kRadarInteriorArea),
                                     off::kSigRadarInteriorArea, "\x66\x90", 2) &&
                        hooks::patch("radar: in interiors (ped)", &mem::at<uint8_t>(off::kRadarInteriorPed),
                                     off::kSigRadarInteriorPed, "\x66\x90", 2) &&
                        hooks::patch("radar: in interiors (hud)", &mem::at<uint8_t>(off::kFnRadarInInterior),
                                     off::kSigRadarInInterior, "\xB0\x01\xC3", 3);
    const bool steady = hooks::attach("CRadar::DrawMap", &mem::at<uint8_t>(off::kFnDrawMap), off::kSigDrawMap,
                                      reinterpret_cast<void*>(&hk_draw_map), reinterpret_cast<void**>(&o_draw_map));
    g_can_clear = hooks::check("radar: horizon away", &mem::at<uint8_t>(off::kFnClearHorizon), off::kSigClearHorizon);
    const bool level = hooks::attach("radar: horizon", &mem::at<uint8_t>(off::kFnRadarHorizon), off::kSigRadarHorizon,
                                     reinterpret_cast<void*>(&hk_horizon), reinterpret_cast<void**>(&o_horizon));
    bool once = true;
    for (const off::RadarOnce& p : off::kRadarOnce)
        once = hooks::patch(p.name, &mem::at<uint8_t>(p.rva), p.signature, p.own, p.size) && once;
    const auto yes = [](bool b) { return b ? "yes" : "no"; };
    SLOG("radar: squares by SA's size %s, with their alpha %s, at the edge %s, in interiors %s, each mark once %s, steady for passengers %s, "
         "horizon only in planes %s",
         yes(small), yes(faint), yes(edge), yes(inside), yes(once), yes(steady), yes(level));
    return small && faint && sized && edge && inside && once && steady && level;
}

}  // namespace sampde::radarmap
