#pragma once

#include <cstdint>
#include <vector>

#include "game/aboard.h"
#include "game/ped.h"
#include "net/bitstream.h"
#include "net/samp.h"

// The vehicles of the server. Each one is an ordinary car of the game; who sits inside is up to riders.cpp
// and localplayer.cpp, what moves it is the game's physics plus the packets of its driver.
namespace sampde::vehicles {

void install();  // the hook create_car needs, at the start

void configure(const net::ServerInfo& server);
void reset();  // the session is over: they all go with the next update

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours
// Another player drives it, once per packet. They stop when the vehicle has nobody at the wheel any more.
void driven(const net::CarSync& s, uint64_t received_us);
void undriven(int id);
// Nobody drives it, another player tells where it is; and the trailer behind the vehicle `cab` of the player who tells.
void empty_at(const net::EmptySync& s, uint64_t received_us);
void trailer_at(int cab, const net::TrailerSync& s);
// The other way round: the empty ones that roll near our player and nearer to nobody else (`others`: where they are).
// Every frame after update(). heard: the server listens to us; not while the window is behind another one, or our player
// is dead or watches somebody. SA's world stood still then, this one goes on.
void tell(const std::vector<ped::Vec3>& others, net::Session& server, bool heard);
// It goes along its driver's way at the speed update() gave it for this frame: the game's own physics must leave that be.
bool gliding(uintptr_t vehicle);
bool leaning(uintptr_t vehicle, float& angle);  // and how a two-wheeler is to lean after that

// Creates, removes, repaints and moves them. Every frame while the scripts run, before anything else that
// touches a vehicle.
void update(bool in_world);
bool prepare_prototype_physics();

uintptr_t find(int id);       // CVehicle*, 0 = it is not in the world now
bool known(int id);           // the server has it here, even if it is still loading
void counts(int& in_world, int& models);  // the server's vehicles in the world here, and how many models they have
int id_of(uintptr_t vehicle);  // -1 = not one of the server's
// What the server wants of the vehicle's engine: 1 running, 0 off, -1 the game's say. Cheap, any time.
int engine_wish(uintptr_t vehicle);
bool place(int id, ped::Vec3& where);
bool point(int id, const ped::Vec3& offset, ped::Vec3& where);  // a place on it, `offset` from its middle
// Whose seat this place is, by where the server has them, see seats::guess: the vehicle, -1 = none, and the seat.
int with_seat_at(const ped::Vec3& where, int& seat);
uintptr_t to_ride(const ped::Vec3& from);  // the one the passenger's key means there, see seats::rank; 0 = none

// /dl: the server's vehicles near a place, with what SA-MP writes over them.
struct Nearby {
    int id = 0, model = 0, kind = 0, seats = 0, trailer = -1, colour1 = -1, colour2 = -1;  // kind: car::Kind
    float health = 0, distance = 0;
    ped::Vec3 position, spawn;
};
std::vector<Nearby> around(const ped::Vec3& from, float within);
bool pass_each_other();  // the server has switched off their collisions (DisableRemoteVehicleCollisions)
bool colours(int id, int& colour1, int& colour2);  // as the server gave them; false: not one of its vehicles

// How fast it goes by the last packet of its driver, in units per 1/50 s; -1: no other player drives it.
float told_speed(uintptr_t vehicle);
// It has blown up, or gone under near our player: the last one who drove it tells the server.
bool lost(int id);

// For those who stand on it, see aboard.h. How it was at that time (ticks of our clock); false: it is not in the world.
bool was(int id, double ticks, aboard::Pose& then);
// A packet that only says where in the world: is it on one? driverless: on one that nobody drives, as a trailer.
void boarded(aboard::Stand& s, const aboard::Packet& p, bool driverless);
bool carries(int id);  // and does that one move, so that it takes the player along

}  // namespace sampde::vehicles
