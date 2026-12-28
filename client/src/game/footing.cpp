#include "game/footing.h"

#include <algorithm>
#include <cmath>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/remote.h"
#include "hooks.h"

namespace sampde::footing {
namespace {

using mem::field;
using ped::Vec3;

constexpr float kSunk = 0.35f;  // metres under its floor: it went through, or the floor came after it had fallen
constexpr float kSame = 0.2f;   // floors that differ less are the same one
constexpr int kTries = 3;       // a floor it went through so often does not carry it
constexpr int kMostLinks = 4;   // one thing on another one on the vehicle,
constexpr int kMostPast = 8;    // and their surfaces above each other
constexpr float kThin = 0.01f;

// CEventInAir::AffectsPed. The game asks it for a ped that stands on nothing: true, and the ped drops what it does and
// falls, with the pictures of falling.
using InAirFn = bool(__fastcall*)(uintptr_t event, uintptr_t ped);
InAirFn o_in_air = nullptr;

bool __fastcall hk_in_air(uintptr_t event, uintptr_t ped) {
    if (ped != ped::local() && online::in_session() && (held(ped) || !remote::may_fall(ped))) return false;
    return o_in_air(event, ped);
}

// CCivilianPed::ProcessControl. samp.dll 0.3.7-R1 (hook 0x9dfa0) takes the speed along the ground from every one of them,
// before and after: nobody pushes an actor of the server away, and its animations do not walk off with it.
using ControlFn = void(__fastcall*)(uintptr_t ped);
ControlFn o_civilian_control = nullptr;

void stand_still(uintptr_t ped) { ped::set_speed(ped, {0, 0, ped::speed(ped).z}); }

void __fastcall hk_civilian_control(uintptr_t ped) {
    const bool ours = online::in_session();
    if (ours) stand_still(ped);
    o_civilian_control(ped);
    if (ours) stand_still(ped);
}

// Off the thing under its feet (r9), then on as on the ground: "xor r9d, r9d; jmp".
constexpr uint8_t kAsOnTheGround[] = {0x45, 0x33, 0xC9, 0xE9, 0x42, 0x02, 0x00, 0x00};

}  // namespace

Watch::Do Watch::look(bool held, bool found, float floor, float feet) {
    const bool same = std::fabs(floor - floor_) < kSame;
    if (held) {
        if (!found || (same && sunk_ >= kTries)) return Do::kNothing;
        if (!same) sunk_ = 0;
        floor_ = floor;
        return Do::kLetGo;
    }
    if (found && feet > floor - kSunk) {
        floor_ = floor;
        return Do::kNothing;
    }
    if (found && same) ++sunk_;
    return Do::kHold;
}

bool hangs_on(uintptr_t thing, uintptr_t carrier) {
    for (int links = 0; thing && links < kMostLinks; ++links) {
        if ((field<uint8_t>(thing, off::kEntityStatus) & 7) != off::kEntityIsObject) return false;
        thing = field<uintptr_t>(thing, off::kPedAttachedTo);
        if (thing && thing == carrier) return true;
    }
    return false;
}

bool floor_under(const Vec3& p, float reach, float& height, uintptr_t but, uintptr_t whose) {
    // bool CWorld::ProcessLineOfSight(a, b, CColPoint& hit, CEntity*& what, buildings, vehicles, peds, objects, dummies,
    //                                 see_through, camera, shoot_through, ?)
    using Fn = bool(__fastcall*)(const Vec3*, const Vec3*, float*, uintptr_t*, bool, bool, bool, bool, bool, bool, bool, bool,
                                 uintptr_t);
    Vec3 from = p;
    const Vec3 end = {p.x, p.y, p.z - reach};
    uintptr_t& ignored = mem::at<uintptr_t>(off::kIgnoredEntity);
    const uintptr_t before = ignored;
    ignored = but;
    bool found = false;
    for (int past = 0; !found && past < kMostPast && from.z > end.z; ++past) {
        alignas(16) float hit[32] = {};  // the point comes first
        uintptr_t what = 0;
        if (!mem::fn<Fn>(off::kFnProcessLineOfSight)(&from, &end, hit, &what, true, but != 0, false, true, false, false, false,
                                                     false, 0))
            break;
        found = !hangs_on(what, but) && !hangs_on(what, whose);
        if (found) height = hit[2];
        else from.z = std::min(hit[2], from.z) - kThin;
    }
    ignored = before;
    return found;
}

void hold(uintptr_t ped) {
    field<uint32_t>(ped, off::kPhysicalFlags) |= off::kPhysicalStaysPut;
    ped::set_speed(ped, {});
}

void let_go(uintptr_t ped) {
    field<uint32_t>(ped, off::kPhysicalFlags) &= ~off::kPhysicalStaysPut;
    ped::set_speed(ped, {});
}

bool held(uintptr_t ped) { return (field<uint32_t>(ped, off::kPhysicalFlags) & off::kPhysicalStaysPut) != 0; }

bool install() {
    const bool line = hooks::check("CWorld::ProcessLineOfSight", &mem::at<uint8_t>(off::kFnProcessLineOfSight), off::kSigProcessLineOfSight);
    const bool air = hooks::attach("CEventInAir::AffectsPed", &mem::at<uint8_t>(off::kFnInAirAffects), off::kSigInAirAffects,
                                   reinterpret_cast<void*>(&hk_in_air), reinterpret_cast<void**>(&o_in_air));
    const bool still = hooks::attach("CCivilianPed::ProcessControl", &mem::at<uint8_t>(off::kFnCivilianControl), off::kSigCivilianControl,
                                     reinterpret_cast<void*>(&hk_civilian_control), reinterpret_cast<void**>(&o_civilian_control));
    // samp.dll 0.3.7-R1 changes the same place ("xor eax, eax" at 0x5E1E70). Floors built of objects are what servers are
    // made of: with the game's own rule everybody slides on them as on ice, past a stop and sideways through a turn.
    const bool grip = hooks::patch("grip on objects", &mem::at<uint8_t>(off::kPedOnSomething), off::kSigPedOnSomething, kAsOnTheGround,
                                   sizeof(kAsOnTheGround));
    return line && air && still && grip;
}

}  // namespace sampde::footing
