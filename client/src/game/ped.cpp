#include "game/ped.h"

#include <cmath>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/pool.h"

namespace sampde::ped {
namespace {

using mem::at;
using mem::field;

const pool::Pool* peds() { return at<const pool::Pool*>(off::kPedPool); }

uintptr_t matrix(uintptr_t ped) { return field<uintptr_t>(ped, off::kEntityMatrix); }

Vec3& position_ref(uintptr_t ped) {
    const uintptr_t m = matrix(ped);
    return m ? field<Vec3>(m, 0x30) : field<Vec3>(ped, off::kEntityPosition);
}

}  // namespace

uintptr_t local() { return at<uintptr_t>(off::kPlayers + off::kPlayerInfoPed); }

uintptr_t from_handle(int32_t handle) { return pool::from_handle(peds(), off::kPedSize, handle); }

int32_t handle_of(uintptr_t ped) { return pool::handle_of(peds(), off::kPedSize, ped); }

bool pool_has_room() { return pool::free_slots(peds()) > 0; }

Vec3 position(uintptr_t ped) { return position_ref(ped); }

void set_position(uintptr_t ped, const Vec3& p) { position_ref(ped) = p; }

void teleport(uintptr_t ped, const Vec3& p) {
    mem::fn<void(__fastcall*)(uintptr_t, const Vec3*)>(off::kFnPedTeleport)(ped, &p);
}

Vec3 speed(uintptr_t ped) { return field<Vec3>(ped, off::kPhysicalSpeed); }

void set_speed(uintptr_t ped, const Vec3& v) { field<Vec3>(ped, off::kPhysicalSpeed) = v; }

float heading(uintptr_t ped) { return field<float>(ped, off::kPedHeading); }

void set_heading(uintptr_t ped, float radians) {
    field<float>(ped, off::kPedHeading) = radians;
    field<float>(ped, off::kPedHeadingTarget) = radians;
    const uintptr_t m = matrix(ped);
    if (!m) {
        field<float>(ped, off::kEntityHeading) = radians;
        return;
    }
    const float s = std::sin(radians), c = std::cos(radians);
    field<Vec3>(m, 0x00) = {c, s, 0.0f};
    field<Vec3>(m, 0x10) = {-s, c, 0.0f};
    field<Vec3>(m, 0x20) = {0.0f, 0.0f, 1.0f};
}

bool standing(uintptr_t ped) { return (field<uint32_t>(ped, off::kPedFlags) & off::kPedStanding) != 0; }

bool ducking(uintptr_t ped) { return (field<uint32_t>(ped, off::kPedFlags) & off::kPedDucking) != 0; }

bool dying(uintptr_t ped) {
    const int32_t state = field<int32_t>(ped, off::kPedState);
    return state == off::kPedDying || state == off::kPedDead;
}

bool in_vehicle(uintptr_t ped) {
    return (field<uint32_t>(ped, off::kPedFlags) & off::kPedInVehicle) != 0 && field<uintptr_t>(ped, off::kPedVehicle) != 0;
}

uintptr_t vehicle(uintptr_t ped) { return in_vehicle(ped) ? field<uintptr_t>(ped, off::kPedVehicle) : 0; }

uintptr_t task_vehicle(uintptr_t ped, int task) {
    const uintptr_t mind = field<uintptr_t>(ped, off::kPedIntelligence);
    if (!mind) return 0;
    using FindFn = uintptr_t(__fastcall*)(uintptr_t tasks, int32_t type);
    const uintptr_t found = mem::fn<FindFn>(off::kFnFindActiveTask)(mind + off::kIntelligenceTasks, task);
    return found ? field<uintptr_t>(found, off::kTaskVehicle) : 0;
}

uintptr_t find_task(uintptr_t ped, int task) {
    const uintptr_t mind = field<uintptr_t>(ped, off::kPedIntelligence);
    if (!mind) return 0;
    using FindFn = uintptr_t(__fastcall*)(uintptr_t tasks, int32_t type);
    return mem::fn<FindFn>(off::kFnFindActiveTask)(mind + off::kIntelligenceTasks, task);
}

bool task_running(uintptr_t ped, int task) { return find_task(ped, task) != 0; }

int task_in(uintptr_t ped, int place) {
    const uintptr_t mind = field<uintptr_t>(ped, off::kPedIntelligence);
    const uintptr_t task =
        mind ? field<uintptr_t>(mind, off::kIntelligenceTasks + static_cast<uintptr_t>(place) * sizeof(uintptr_t)) : 0;
    using TypeFn = int32_t(__fastcall*)(uintptr_t);
    return task ? field<TypeFn>(field<uintptr_t>(task, 0), off::kVtTaskType)(task) : -1;
}

void update_actor(uintptr_t ped) { mem::fn<void(__fastcall*)(uintptr_t)>(off::kFnUpdateActor)(ped); }

int weapon(uintptr_t ped) {
    const int slot = field<int8_t>(ped, off::kPedWeaponSlot);
    if (slot < 0 || slot > 12) return 0;
    return field<int32_t>(ped, off::kPedWeapons + static_cast<uintptr_t>(slot) * off::kWeaponSize);
}

Weapon weapon_in_slot(uintptr_t ped, int slot) {
    if (slot < 0 || slot >= off::kWeaponSlots) return {};
    const uintptr_t w = ped + off::kPedWeapons + static_cast<uintptr_t>(slot) * off::kWeaponSize;
    return {field<int32_t>(w, 0), field<int32_t>(w, off::kWeaponAmmo)};
}

bool has_weapon(uintptr_t ped, int type) {
    for (int slot = 0; slot < off::kWeaponSlots; ++slot) {
        if (weapon_in_slot(ped, slot).type == type) return true;
    }
    return false;
}

float health(uintptr_t ped) { return field<float>(ped, off::kPedHealth); }

void set_health(uintptr_t ped, float health) { field<float>(ped, off::kPedHealth) = health; }

float armour(uintptr_t ped) { return field<float>(ped, off::kPedArmour); }

void set_armour(uintptr_t ped, float armour) { field<float>(ped, off::kPedArmour) = armour; }

int last_damage_weapon(uintptr_t ped) { return field<int8_t>(ped, off::kPedLastDamageWeapon); }

uintptr_t last_damage_by(uintptr_t ped) { return field<uintptr_t>(ped, off::kPedLastDamageBy); }

uintptr_t aims_at(uintptr_t ped) {
    const uintptr_t who = field<uintptr_t>(ped, off::kPedAimsAt);
    return who && handle_of(who) >= 0 ? who : 0;
}

int area(uintptr_t ped) { return field<uint8_t>(ped, off::kEntityArea); }

}  // namespace sampde::ped
