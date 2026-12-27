#include "game/mounted.h"

#include <algorithm>
#include <array>

#include "game/car.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::mounted {
namespace {

using mem::at;
using mem::field;

constexpr uint32_t kMarkedFor = 1500;  // ms: a rocket follows what a Hydra has had before it for so long

const Driver* (*g_theirs)() = nullptr;

using AircraftFn = uintptr_t(__fastcall*)(uintptr_t car, uint8_t* gun, int32_t* rocket);
using MarkFn = uintptr_t(__fastcall*)(uintptr_t car, uintptr_t last);
using TankFn = void(__fastcall*)(uintptr_t car);
using WaterFn = void(__fastcall*)(uintptr_t car, uintptr_t fire);
using NitroFn = void(__fastcall*)(uintptr_t car, int8_t boosts);
AircraftFn o_aircraft = nullptr;
TankFn o_tank = nullptr;
WaterFn o_water = nullptr;
NitroFn o_nitro = nullptr;
bool g_marks = false;

// What it has before it, once it has had that long enough. The game shows it in our crosshair, theirs is not for us.
uintptr_t marked(uintptr_t car, bool looks) {
    uint32_t& since = field<uint32_t>(car, off::kPlaneMarksSince);
    uintptr_t& last = field<uintptr_t>(car, off::kPlaneMarks);
    if (!looks || !g_marks) {
        since = 0;
        last = 0;
        return 0;
    }
    const uint32_t now = at<uint32_t>(off::kTimeMs);
    using Crosshair = std::array<uint8_t, off::kCrosshairSize>;
    Crosshair& crosshair = at<Crosshair>(off::kCrosshair);
    const Crosshair ours = crosshair;
    const uintptr_t target = mem::fn<MarkFn>(off::kFnMarkTarget)(car, last);
    crosshair = ours;
    if (!since || !target || target != last) since = now;
    last = target;
    return now - since > kMarkedFor ? target : 0;
}

// The game drops them where a Hydra asks its keys, every 2 s at most, and forgets there what it has marked.
void drop_flares(uintptr_t car) {
    const uint32_t since = field<uint32_t>(car, off::kPlaneMarksSince);
    const uintptr_t last = field<uintptr_t>(car, off::kPlaneMarks);
    field<uint8_t>(car, off::kPlaneFlares) = 1;
    uint8_t gun = 0;
    int32_t rocket = 0;
    o_aircraft(car, &gun, &rocket);
    field<uint32_t>(car, off::kPlaneMarksSince) = since;
    field<uintptr_t>(car, off::kPlaneMarks) = last;
}

uintptr_t __fastcall hk_aircraft(uintptr_t car, uint8_t* gun, int32_t* rocket) {
    const Driver* d = g_theirs();
    if (!d) return o_aircraft(car, gun, rocket);
    const int model = car::model(car);
    const Fires f = of_aircraft(model, d->held, d->pressed);
    *gun = f.gun;
    *rocket = f.rocket;
    if (model != kHydra) return 0;
    const uintptr_t target = marked(car, f.marks);
    if (f.flares) drop_flares(car);
    if (!f.rocket || !target) return 0;
    *rocket = 2;  // it follows that
    return target;
}

// The game takes these for the player's whose number is in focus. Theirs has the second place meanwhile, see remote.cpp.
class InFocus {
  public:
    InFocus() : before_(at<uint8_t>(off::kPlayerInFocus)) { at<uint8_t>(off::kPlayerInFocus) = 1; }
    ~InFocus() { at<uint8_t>(off::kPlayerInFocus) = before_; }
    InFocus(const InFocus&) = delete;
    InFocus& operator=(const InFocus&) = delete;

  private:
    const uint8_t before_;
};

void __fastcall hk_tank(uintptr_t car) {
    const Driver* d = g_theirs();
    if (!d) return o_tank(car);
    const InFocus theirs;
    uint32_t& fired = at<uint32_t>(off::kPlayers + off::kPlayerInfoSize + off::kPlayerInfoBigGun);
    fired = *d->fired;
    o_tank(car);
    *d->fired = fired;
}

void __fastcall hk_water(uintptr_t car, uintptr_t fire) {
    if (!g_theirs()) return o_water(car, fire);
    const InFocus theirs;
    o_water(car, fire);
}

void __fastcall hk_nitro(uintptr_t car, int8_t boosts) {
    const Driver* d = boosts == 0 ? g_theirs() : nullptr;
    uint8_t& status = field<uint8_t>(car, off::kEntityStatus);
    const bool ready = field<float>(car, off::kCarNitroLeft) == 1 && field<int8_t>(car, off::kCarNitro) > 0;
    if (!d || !ready || !burns_nitro(d->held) || status >> 3 != 0) return o_nitro(car, boosts);
    // A car that drives by itself burns it as soon as there is some.
    status = static_cast<uint8_t>(status | off::kStatusPhysics << 3);
    o_nitro(car, boosts);
    status &= 7;
}

}  // namespace

bool for_tank(uintptr_t from) { return from == off::kTankAsks; }

int asked(uintptr_t from, uint16_t held, uint16_t pressed) {
    if (for_tank(from)) return key_of(pressed) != Key::None;
    return from == off::kWaterAsks || from == off::kPredatorAsks ? key_of(held) != Key::None : -1;
}

void install(const Driver* (*theirs)()) {
    g_theirs = theirs;
    const auto hook = [](const char* name, uintptr_t rva, const char* sig, auto detour, auto& original) {
        return hooks::attach(name, &at<uint8_t>(rva), sig, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(&original));
    };
    g_marks = hooks::check("what a Hydra has before it", &at<uint8_t>(off::kFnMarkTarget), off::kSigMarkTarget);
    hook("what an aircraft fires", off::kFnAircraftFires, off::kSigAircraftFires, &hk_aircraft, o_aircraft);
    hook("CAutomobile::TankControl", off::kFnTankControl, off::kSigTankControl, &hk_tank, o_tank);
    hook("CAutomobile::FireTruckControl", off::kFnWaterControl, off::kSigWaterControl, &hk_water, o_water);
    hook("CAutomobile::NitrousControl", off::kFnNitrousControl, off::kSigNitrousControl, &hk_nitro, o_nitro);
}

bool fill_nitro(uintptr_t car, int8_t boosts) {
    if (!o_nitro) return false;
    o_nitro(car, boosts);
    return true;
}

}  // namespace sampde::mounted
