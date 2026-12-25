#pragma once

#include <cstdint>

// The game's CPed objects, by pointer. Game thread only.
namespace sampde::ped {

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

uintptr_t local();                      // this client's player, 0 while there is none
uintptr_t from_handle(int32_t handle);  // 0 for a stale handle
int32_t handle_of(uintptr_t ped);       // -1 when the pool does not hold it
bool pool_has_room();

Vec3 position(uintptr_t ped);
void set_position(uintptr_t ped, const Vec3& p);  // moves it, its tasks go on
void teleport(uintptr_t ped, const Vec3& p);      // far away: also clears the tasks

Vec3 speed(uintptr_t ped);  // game units per 1/50 s
void set_speed(uintptr_t ped, const Vec3& v);

float heading(uintptr_t ped);  // radians, 0 = north, counter-clockwise
void set_heading(uintptr_t ped, float radians);

bool standing(uintptr_t ped);
bool ducking(uintptr_t ped);
bool dying(uintptr_t ped);  // or dead already, whatever its health says
bool in_vehicle(uintptr_t ped);
uintptr_t vehicle(uintptr_t ped);  // the one it sits in, 0 = none
// The vehicle of one of its running tasks (off::kTaskEnterAsDriver...), 0 while it does not run.
uintptr_t task_vehicle(uintptr_t ped, int task);
uintptr_t find_task(uintptr_t ped, int task);  // the CTask of that type (SA's eTaskType) among its active ones, 0: none
bool task_running(uintptr_t ped, int task);
int task_in(uintptr_t ped, int place);         // the type of the first task there, off::kScriptedTask...; -1 = none
void update_actor(uintptr_t ped);              // it is seen where it is now, not only after the game's next step
int weapon(uintptr_t ped);  // the weapon in hand, 0 = fist
struct Weapon {
    int type = 0;
    int ammo = 0;
};
Weapon weapon_in_slot(uintptr_t ped, int slot);  // slot 0..12
bool has_weapon(uintptr_t ped, int type);
float health(uintptr_t ped);
void set_health(uintptr_t ped, float health);  // above 0: a dead ped does not come back with it
float armour(uintptr_t ped);
void set_armour(uintptr_t ped, float armour);
// What hurt it last: the weapon (or 49 car, 51 explosion, 53 drowned, 54 fall...) and who.
int last_damage_weapon(uintptr_t ped);
uintptr_t last_damage_by(uintptr_t ped);  // a CEntity, 0 = nobody
uintptr_t aims_at(uintptr_t ped);         // the ped under the crosshair of its gun, 0 = nobody
int area(uintptr_t ped);  // interior id

}  // namespace sampde::ped
