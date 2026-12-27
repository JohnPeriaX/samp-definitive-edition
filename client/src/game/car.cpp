#include "game/car.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/pool.h"
#include "hooks.h"

namespace sampde::car {
namespace {

using mem::at;
using mem::field;

constexpr float kPedBase = 1.0f;  // a standing ped's position is so far above its feet

const pool::Pool* cars() { return at<const pool::Pool*>(off::kVehiclePool); }

uintptr_t matrix(uintptr_t car) { return field<uintptr_t>(car, off::kEntityMatrix); }

uint32_t& flags(uintptr_t car) { return field<uint32_t>(car, off::kEntityFlags); }

// Cars, trucks, quads, aircraft and trailers have parts that break off; two-wheelers and boats do not.
bool has_parts(uintptr_t car) {
    const Kind k = kind(car);
    return k == Kind::Automobile || k == Kind::MonsterTruck || k == Kind::Quad || k == Kind::Heli || k == Kind::Plane ||
           k == Kind::Trailer;
}

bool two_wheeler(uintptr_t car) { return kind(car) == Kind::Bike || kind(car) == Kind::Bmx; }

// The parts of a car's model that are its bonnet, boot and doors.
constexpr int kDoorNode[6] = {0x10, 0x11, 0xa, 0x8, 0xb, 0x9};

// Bit of SA-MP's tyre status for each wheel of the game: front left, rear left, front right, rear right.
constexpr int kTyreBit[4] = {3, 2, 1, 0};

void update_actor(uintptr_t car) { mem::fn<void(__fastcall*)(uintptr_t)>(off::kFnUpdateActor)(car); }

// The vehicle whose damage set_damage shows right now, and what it was like before.
uintptr_t g_shown = 0;
Damage g_before;
bool g_arrives = false;

// Is the part missing that belongs to this node of the model?
bool gone(const Damage& d, int node) {
    const auto door = [&](int k) { return (d.doors >> 8 * k & 0xff) == off::kDoorGone; };
    const auto panel = [&](int k) { return (d.panels >> 4 * k & 0xf) == off::kPanelGone; };
    switch (node) {
    case 0x08: return door(3);   // front right
    case 0x0a: return door(2);   // front left
    case 0x0c: return panel(5);  // front bumper
    case 0x0d: return panel(6);  // rear bumper
    case 0x0e: return panel(1);
    case 0x0f: return panel(0);
    case 0x10: return door(0);   // bonnet
    case 0x11: return door(1);   // boot
    default: return false;
    }
}

using SpawnPartFn = uintptr_t(__fastcall*)(uintptr_t car, int32_t node, uint32_t how);
SpawnPartFn o_spawn_part = nullptr;

// The game lets every missing part fly off whenever the damage is shown, also one that is gone for long.
uintptr_t __fastcall hk_spawn_part(uintptr_t car, int32_t node, uint32_t how) {
    if (car == g_shown && (g_arrives || gone(g_before, node))) return 0;
    return o_spawn_part(car, node, how);
}

}  // namespace

void install() {
    hooks::attach("CAutomobile::SpawnFlyingComponent", &at<uint8_t>(off::kFnSpawnPart), off::kSigSpawnPart,
                  reinterpret_cast<void*>(&hk_spawn_part), reinterpret_cast<void**>(&o_spawn_part));
}

uintptr_t from_handle(int32_t handle) { return pool::from_handle(cars(), off::kVehicleSize, handle); }

int32_t handle_of(uintptr_t car) { return pool::handle_of(cars(), off::kVehicleSize, car); }

int free_slots() { return pool::free_slots(cars()); }

int model(uintptr_t car) { return field<int16_t>(car, off::kEntityModel); }

Kind kind(uintptr_t car) { return field<Kind>(car, off::kVehicleKind); }

bool floats(uintptr_t car) {
    const Kind k = kind(car);
    return k == Kind::Boat || k == Kind::Heli || k == Kind::Plane;
}

bool wrecked(uintptr_t car) { return field<uint8_t>(car, off::kEntityStatus) >> 3 == off::kStatusWrecked; }

bool under_water(uintptr_t car) { return (field<uint32_t>(car, off::kPhysicalFlags) & off::kPhysicalUnderWater) != 0; }

Vec3 position(uintptr_t car) {
    const uintptr_t m = matrix(car);
    return m ? field<Vec3>(m, 0x30) : field<Vec3>(car, off::kEntityPosition);
}

rot::Quat rotation(uintptr_t car) {
    const uintptr_t m = matrix(car);
    if (!m) {
        const float half = field<float>(car, off::kEntityHeading) / 2;
        return {std::cos(half), 0, 0, std::sin(half)};
    }
    return rot::from_basis({field<Vec3>(m, 0x00), field<Vec3>(m, 0x10), field<Vec3>(m, 0x20)});
}

Vec3 point(uintptr_t car, const Vec3& o) {
    Vec3 at = position(car);
    const uintptr_t m = matrix(car);
    if (!m) return {at.x + o.x, at.y + o.y, at.z + o.z};
    const Vec3 r = field<Vec3>(m, 0x00), f = field<Vec3>(m, 0x10), u = field<Vec3>(m, 0x20);
    at.x += r.x * o.x + f.x * o.y + u.x * o.z;
    at.y += r.y * o.x + f.y * o.y + u.y * o.z;
    at.z += r.z * o.x + f.z * o.y + u.z * o.z;
    return at;
}

Vec3 offset(uintptr_t car, const Vec3& p) {
    const Vec3 at = position(car), d = {p.x - at.x, p.y - at.y, p.z - at.z};
    const uintptr_t m = matrix(car);
    if (!m) return d;
    const auto along = [&](uintptr_t row) {
        const Vec3 axis = field<Vec3>(m, row);
        return d.x * axis.x + d.y * axis.y + d.z * axis.z;
    };
    return {along(0x00), along(0x10), along(0x20)};
}

float distance(uintptr_t car, const Vec3& p) {
    const Vec3 o = offset(car, p);
    const float* box = mem::fn<const float*(__fastcall*)(uintptr_t)>(off::kFnEntityBox)(car);
    if (!box) return std::hypot(o.x, o.y, o.z);
    const auto outside = [](float v, float least, float most) { return std::max({0.0f, least - v, v - most}); };
    return std::hypot(outside(o.x, box[0], box[3]), outside(o.y, box[1], box[4]), outside(o.z, box[2], box[5]));
}

void set_position(uintptr_t car, const Vec3& p) {
    const uintptr_t m = matrix(car);
    (m ? field<Vec3>(m, 0x30) : field<Vec3>(car, off::kEntityPosition)) = p;
    update_actor(car);
}

void set_rotation(uintptr_t car, const rot::Quat& q) {
    const uintptr_t m = matrix(car);
    if (!m) return;
    const rot::Basis b = rot::to_basis(q);
    field<Vec3>(m, 0x00) = b.right;
    field<Vec3>(m, 0x10) = b.forward;
    field<Vec3>(m, 0x20) = b.up;
    update_actor(car);
}

void teleport(uintptr_t car, const Vec3& p) {
    const uintptr_t vtable = field<uintptr_t>(car, 0);
    field<void(__fastcall*)(uintptr_t, const Vec3*, bool)>(vtable, off::kVtTeleport)(car, &p, false);
    update_actor(car);
}

Vec3 speed(uintptr_t car) { return field<Vec3>(car, off::kPhysicalSpeed); }

void set_speed(uintptr_t car, const Vec3& v) { field<Vec3>(car, off::kPhysicalSpeed) = v; }

Vec3 turn_speed(uintptr_t car) { return field<Vec3>(car, off::kPhysicalTurnSpeed); }

void set_turn_speed(uintptr_t car, const Vec3& v) { field<Vec3>(car, off::kPhysicalTurnSpeed) = v; }

void rotor_at_speed(uintptr_t heli) {
    float& speed = field<float>(heli, off::kHeliRotorSpeed);
    speed = std::max(speed, off::kHeliRotorFull);
}

float health(uintptr_t car) { return field<float>(car, off::kVehicleHealth); }

void set_health(uintptr_t car, float v) { field<float>(car, off::kVehicleHealth) = v; }

bool engine(uintptr_t car) { return (field<uint8_t>(car, off::kVehicleEngine) & 0x10) != 0; }

bool siren(uintptr_t car) { return (field<uint8_t>(car, off::kVehicleSiren) & 0x80) != 0; }

void set_siren(uintptr_t car, bool on) {
    uint8_t& b = field<uint8_t>(car, off::kVehicleSiren);
    b = static_cast<uint8_t>(on ? b | 0x80 : b & 0x7f);
}

void set_alarm(uintptr_t car, bool on) {
    constexpr uint16_t kSoundsMs = 20000;  // samp.dll 0xe4f2
    set_siren(car, on);
    field<uint16_t>(car, off::kVehicleAlarm) = on ? kSoundsMs : 0;
}

bool gear_up(uintptr_t car) { return kind(car) == Kind::Plane && field<float>(car, off::kPlaneGearUp) > 0.5f; }

bool locked(uintptr_t car) { return field<int32_t>(car, off::kVehicleDoorLock) == 2; }

void set_area(uintptr_t car, int area) { field<uint8_t>(car, off::kEntityArea) = static_cast<uint8_t>(area); }

uintptr_t trailer(uintptr_t car) { return field<uintptr_t>(car, off::kVehicleTrailer); }

bool towed(uintptr_t car) { return field<uintptr_t>(car, off::kVehicleTowedBy) != 0; }

Damage damage(uintptr_t car) {
    Damage d;
    if (!has_parts(car)) return d;
    d.panels = field<uint32_t>(car, off::kDamagePanels);
    memcpy(&d.doors, &field<uint8_t>(car, off::kDamageDoors), sizeof(d.doors));
    d.lights = lights_told(field<uint32_t>(car, off::kDamageLights));
    for (int k = 0; k < 4; ++k) {
        if (field<uint8_t>(car, off::kDamageTyres + static_cast<uintptr_t>(k)) != 0)
            d.tyres = static_cast<uint8_t>(d.tyres | 1 << kTyreBit[k]);
    }
    return d;
}

void set_damage(uintptr_t car, const Damage& d, bool arrives) {
    const uintptr_t vtable = field<uintptr_t>(car, 0);
    const auto fix = field<void(__fastcall*)(uintptr_t)>(vtable, off::kVtVehicleFix);
    if (two_wheeler(car)) {
        if (d.tyres == 0) {
            fix(car);
            return;
        }
        const auto burst = field<bool(__fastcall*)(uintptr_t, uint8_t, bool)>(vtable, off::kVtBurstTyre);
        uint8_t& tough = field<uint8_t>(car, off::kVehicleToughTyres);
        const uint8_t was = tough;
        tough &= 0x7f;
        if (d.tyres & 0x2) burst(car, 0, false);  // front
        if (d.tyres & 0x1) burst(car, 1, false);
        tough = was;
        return;
    }
    if (!has_parts(car)) return;
    const Damage before = damage(car);
    // Strobe lights of scripts break and mend the lights several times a second, and nothing else.
    field<uint32_t>(car, off::kDamageLights) = lights_kept(d.lights);
    if (before.panels == d.panels && before.doors == d.doors && before.tyres == d.tyres) return;
    if (mends(before, d)) fix(car);
    field<uint32_t>(car, off::kDamagePanels) = d.panels;
    memcpy(&field<uint8_t>(car, off::kDamageDoors), &d.doors, sizeof(d.doors));
    field<uint32_t>(car, off::kDamageLights) = lights_kept(d.lights);
    for (int k = 0; k < 4; ++k)
        field<uint8_t>(car, off::kDamageTyres + static_cast<uintptr_t>(k)) = (d.tyres >> kTyreBit[k]) & 1;
    g_shown = car;
    g_before = before;
    g_arrives = arrives;
    mem::fn<void(__fastcall*)(uintptr_t)>(off::kFnRefreshDamage)(car);
    g_shown = 0;
}

void mend_front_lamps(uintptr_t car) {
    if (has_parts(car)) field<uint32_t>(car, off::kDamageLights) &= ~3u;
}

void set_door(uintptr_t car, int door, bool open) {
    if (kind(car) != Kind::Automobile || door < 0 || door > 5) return;
    const uintptr_t vtable = field<uintptr_t>(car, 0);
    if (field<bool(__fastcall*)(uintptr_t, int)>(vtable, off::kVtDoorGone)(car, door)) return;
    using OpenFn = void(__fastcall*)(uintptr_t, uintptr_t ped, int node, int door, float ratio, bool sound);
    field<OpenFn>(vtable, off::kVtOpenDoor)(car, 0, kDoorNode[door], door, open ? 1.0f : 0.0f, true);
}

void set_window(uintptr_t car, int door, bool open) {
    if (kind(car) != Kind::Automobile || door < 2 || door > 5) return;
    mem::fn<void(__fastcall*)(uintptr_t, uint8_t, bool)>(off::kFnSetWindow)(car, static_cast<uint8_t>(kDoorNode[door]), open);
}

void set_proof(uintptr_t car, bool proof) {
    const int32_t handle = handle_of(car);
    const int on = proof ? 1 : 0;
    native::Command(0x02AC).i(handle).i(on).i(on).i(on).i(on).i(on).run();  // set_car_proofs
    native::Command(0x053F).i(handle).i(1 - on).run();                      // set_can_burst_car_tires
}

bool ground_loaded(uintptr_t car) {
    using LoadedFn = bool(__fastcall*)(const Vec3*, int32_t area);
    const Vec3 p = position(car);
    const int32_t area = field<uint8_t>(car, off::kEntityArea);
    return mem::fn<LoadedFn>(off::kFnHasCollision)(&p, area) && mem::fn<LoadedFn>(off::kFnHasIpls)(&p, area);
}

float depth(uintptr_t car) {
    const float* box = mem::fn<const float*(__fastcall*)(uintptr_t)>(off::kFnEntityBox)(car);
    return box ? std::max(0.0f, -box[2]) : 0.5f;
}

int wheels_down(uintptr_t car) {
    switch (kind(car)) {
    case Kind::Automobile: case Kind::MonsterTruck: case Kind::Quad: case Kind::Heli: case Kind::Plane: case Kind::Trailer:
        return field<uint8_t>(car, off::kCarWheelsDown);
    case Kind::Bike: case Kind::Bmx:
        return field<uint8_t>(car, off::kBikeWheelsDown);
    default:
        return 0;
    }
}

float rest_height(uintptr_t car) {
    switch (kind(car)) {
    case Kind::Automobile: case Kind::MonsterTruck: case Kind::Quad: return field<float>(car, off::kCarRestHeight);
    case Kind::Bike: case Kind::Bmx: return field<float>(car, off::kBikeRestHeight);
    default: return 0;
    }
}

void freeze(uintptr_t car) { flags(car) |= off::kEntityWaitsForGround; }

void unfreeze(uintptr_t car) {
    flags(car) &= ~off::kEntityWaitsForGround;
    wake(car);
}

void wake(uintptr_t car) {
    flags(car) &= ~off::kEntityAsleep;
    // Does nothing for one that is on the list or frozen.
    mem::fn<void(__fastcall*)(uintptr_t)>(off::kFnAddToMovingList)(car);
}

int passenger_seats(uintptr_t car) {
    const int seats = field<uint8_t>(car, off::kVehicleMaxPassengers);
    return seats < off::kVehiclePassengerCount ? seats : off::kVehiclePassengerCount;
}

uintptr_t sitting(uintptr_t car, int seat) {
    if (seat == 0) return field<uintptr_t>(car, off::kVehicleDriver);
    if (seat < 0 || seat > off::kVehiclePassengerCount) return 0;
    return field<uintptr_t>(car, off::kVehiclePassengers + static_cast<uintptr_t>(seat - 1) * sizeof(uintptr_t));
}

int seat_of(uintptr_t car, uintptr_t ped) {
    if (!car || !ped) return -1;
    for (int seat = 0; seat <= off::kVehiclePassengerCount; ++seat) {
        if (sitting(car, seat) == ped) return seat;
    }
    return -1;
}

bool put(uintptr_t ped, uintptr_t car, int seat) {
    const int32_t who = ped::handle_of(ped), where = handle_of(car);
    if (who < 0 || where < 0 || seat < 0 || seat > off::kVehiclePassengerCount) return false;
    if (seat == 0) {
        native::Command(0x036A).i(who).i(where).run();  // warp_char_into_car
    } else {
        native::Command(0x0430).i(who).i(where).i(seat - 1).run();  // warp_char_into_car_as_passenger
    }
    return ped::vehicle(ped) == car && sitting(car, seat) == ped;
}

void take_out(uintptr_t ped, const Vec3& to) {
    const int32_t who = ped::handle_of(ped);
    if (who < 0) return;
    native::Command(0x0362).i(who).f(to.x).f(to.y).f(to.z - kPedBase).run();  // warp_char_from_car_to_coord
}

void take_everybody_out(uintptr_t car) {
    const Vec3 p = position(car);
    for (int seat = 0; seat <= off::kVehiclePassengerCount; ++seat) {
        const uintptr_t ped = sitting(car, seat);
        if (ped && ped::vehicle(ped) == car) take_out(ped, {p.x, p.y, p.z + 1.0f});
    }
}

}  // namespace sampde::car
