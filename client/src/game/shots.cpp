#include "game/shots.h"

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/remote.h"
#include "hooks.h"
#include "log.h"

namespace sampde::shots {
namespace {

using InstantFn = bool(__fastcall*)(uintptr_t weapon, uintptr_t by, const float* origin, const float* muzzle,
                                    uintptr_t target, const float* at, const float* drive_by, bool, bool, bool);
using SniperFn = bool(__fastcall*)(uintptr_t weapon, uintptr_t by);
using PhotographFn = bool(__fastcall*)(uintptr_t weapon, uintptr_t by, const float* origin);
InstantFn o_instant = nullptr;
SniperFn o_sniper = nullptr;
PhotographFn o_photograph = nullptr;

// samp.dll (0xa0aa0): for every ped but the local one it says "fired" and does nothing.
bool __fastcall hk_instant(uintptr_t weapon, uintptr_t by, const float* origin, const float* muzzle, uintptr_t target,
                           const float* at, const float* drive_by, bool a, bool b, bool c) {
    return remote::plays(by) || o_instant(weapon, by, origin, muzzle, target, at, drive_by, a, b, c);
}

bool __fastcall hk_sniper(uintptr_t weapon, uintptr_t by) { return remote::plays(by) || o_sniper(weapon, by); }

// The picture would be taken with our camera.
bool __fastcall hk_photograph(uintptr_t weapon, uintptr_t by, const float* origin) {
    return remote::plays(by) || o_photograph(weapon, by, origin);
}

template <typename Fn>
bool hook(const char* name, uintptr_t rva, const char* signature, Fn detour, Fn& original) {
    return hooks::attach(name, &mem::at<uint8_t>(rva), signature, reinterpret_cast<void*>(detour),
                         reinterpret_cast<void**>(&original));
}

}  // namespace

bool install() {
    bool ok = hook("CWeapon::FireInstantHit", off::kFnFireInstantHit, off::kSigFireInstantHit, &hk_instant, o_instant);
    ok &= hook("CWeapon::FireSniper", off::kFnFireSniper, off::kSigFireSniper, &hk_sniper, o_sniper);
    ok &= hook("CWeapon::TakePhotograph", off::kFnTakePhotograph, off::kSigTakePhotograph, &hk_photograph, o_photograph);
    if (!ok) SLOG("shots: the game's guns are not as expected");
    return ok;
}

}  // namespace sampde::shots
