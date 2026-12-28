#pragma once

#include <cstdint>

#include "game/ped.h"
#include "game/rotation.h"

// The game's CVehicle objects, by pointer. Game thread only; the ones marked (script) only while the scripts
// run. Seats are counted like SA-MP does: 0 = the driver, 1 = next to them.
namespace sampde::car {

using ped::Vec3;

enum class Kind : int32_t {
    Automobile = 0, MonsterTruck = 1, Quad = 2, Heli = 3, Plane = 4, Boat = 5, Train = 6, Bike = 9, Bmx = 10, Trailer = 11
};

uintptr_t from_handle(int32_t handle);  // 0 for a stale handle
int32_t handle_of(uintptr_t car);       // -1 when the pool does not hold it
int free_slots();

int model(uintptr_t car);
Kind kind(uintptr_t car);
bool floats(uintptr_t car);   // boats and aircraft
bool wrecked(uintptr_t car);
bool under_water(uintptr_t car);

Vec3 position(uintptr_t car);
rot::Quat rotation(uintptr_t car);
Vec3 point(uintptr_t car, const Vec3& offset);  // a place on it: right, forward and up from its middle
Vec3 offset(uintptr_t car, const Vec3& point);  // and back
float distance(uintptr_t car, const Vec3& p);   // to the box around its body, 0 = inside
void set_position(uintptr_t car, const Vec3& p);  // moves it, the driving goes on
void set_rotation(uintptr_t car, const rot::Quat& q);
void teleport(uintptr_t car, const Vec3& p);      // far away: also stops it

Vec3 speed(uintptr_t car);  // game units per 1/50 s
void set_speed(uintptr_t car, const Vec3& v);
Vec3 turn_speed(uintptr_t car);
void set_turn_speed(uintptr_t car, const Vec3& v);
void rotor_at_speed(uintptr_t heli);  // turns as fast as in flight, at once

float health(uintptr_t car);
void set_health(uintptr_t car, float v);
bool engine(uintptr_t car);  // running
bool siren(uintptr_t car);
void set_siren(uintptr_t car, bool on);
void set_alarm(uintptr_t car, bool on);
bool gear_up(uintptr_t car);  // planes
bool locked(uintptr_t car);
void set_area(uintptr_t car, int area);
uintptr_t trailer(uintptr_t car);  // the one it pulls, 0 = none
bool towed(uintptr_t car);

// SA-MP's damage status (RPC 106), which is how the game keeps it apart from the tyres.
struct Damage {
    uint32_t panels = 0;  // 4 bits each: 4 side panels, windscreen, front and rear bumper
    uint32_t doors = 0;   // 8 bits each: bonnet, boot, driver's and passenger's door; 1 open, 2 and 3 broken, 4 gone
    uint8_t lights = 0;   // 2 bits each: front left, front right, one that is never seen, both at the back
    uint8_t tyres = 0;    // a bit for a burst one: rear right, front right, rear left, front left
    bool operator==(const Damage&) const = default;
};
// Has `to` a part as new that was broken or gone in `from`? The game breaks single parts but mends only the whole
// vehicle. A door that is shut again was not broken, and the lights do not count: the game looks at them in every frame.
constexpr bool mends(const Damage& from, const Damage& to) {
    for (int bit = 0; bit < 32; bit += 4)
        if ((to.panels >> bit & 0xf) < (from.panels >> bit & 0xf)) return true;
    constexpr auto broken = [](uint32_t doors, int bit) { return (doors >> bit & 0xff) / 2; };  // whole, broken, gone
    for (int bit = 0; bit < 32; bit += 8)
        if (broken(to.doors, bit) < broken(from.doors, bit)) return true;
    return (from.tyres & ~to.tyres) != 0;
}
// This game keeps a bit for each of the four lights, in the lowest bits of a dword; the server's own byte goes on top.
constexpr uint32_t lights_kept(uint8_t told) {
    return (told & 0x03 ? 1u : 0u) | (told & 0x0c ? 2u : 0u) | (told & 0xc0 ? 4u | 8u : 0u) | uint32_t{told} << 8;
}
// The other way: the server's byte, and what the game has broken since.
constexpr uint8_t lights_told(uint32_t kept) {
    uint8_t told = static_cast<uint8_t>(kept >> 8);
    const uint32_t broken = kept & ~lights_kept(told);
    for (int k = 0; k < 4; ++k)
        if (broken >> k & 1) told = static_cast<uint8_t>(told | 1 << 2 * k);
    return told;
}
// Has a strobe script left the car with one front lamp broken? The game breaks a lamp only together with the wing or the
// bumper beside it; a script breaks and mends them several times a second, and stops in the middle of that when its driver
// gets out. The server then keeps that one lamp broken for everybody, in a front that is whole.
constexpr bool left_by_strobe(const Damage& d) {
    return ((d.lights & 0x03) != 0) != ((d.lights & 0x0c) != 0) && (d.panels & 0x00F000FF) == 0;
}
Damage damage(uintptr_t car);
void mend_front_lamps(uintptr_t car);  // to be seen here only: damage() still says what the server did
void set_damage(uintptr_t car, const Damage& d, bool arrives);  // (script) arrives: it was like that before we saw it
// As SA-MP does it: doors 0 bonnet, 1 boot, then driver, passenger, back left, back right. Only the angle of it changes:
// one that is broken stays so.
void set_door(uintptr_t car, int door, bool open);    // (script)
void set_window(uintptr_t car, int door, bool open);  // (script) doors 2 to 5
void set_proof(uintptr_t car, bool proof);  // (script) against everything, tyres too
void install();  // what set_damage needs

// Frozen vehicles do not fall through a world whose collision is not loaded yet.
bool ground_loaded(uintptr_t car);  // the game loads it by itself around the player and script vehicles that are not frozen
float depth(uintptr_t car);         // metres from its middle down to the lowest point of its shape
int wheels_down(uintptr_t car);     // how many of its wheels stand on something
float rest_height(uintptr_t car);   // its middle above the road when it stands on its wheels, 0 = it has none
void freeze(uintptr_t car);
void unfreeze(uintptr_t car);
void wake(uintptr_t car);           // a parked one does not move by itself

int passenger_seats(uintptr_t car);
uintptr_t sitting(uintptr_t car, int seat);      // the ped there, 0 = nobody
int seat_of(uintptr_t car, uintptr_t ped);       // -1 = not inside
bool put(uintptr_t ped, uintptr_t car, int seat);  // (script) true: it sits there now
void take_out(uintptr_t ped, const Vec3& to);    // (script) at once, to stand at `to`
void take_everybody_out(uintptr_t car);          // (script)

}  // namespace sampde::car
