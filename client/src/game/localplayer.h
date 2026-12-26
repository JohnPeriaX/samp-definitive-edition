#pragma once

#include <cstdint>

#include "game/ped.h"
#include "net/bitstream.h"
#include "net/samp.h"

// This client's own player and vehicles: what the server wants it to do, and what it does by itself that the
// server has to know. Game thread only.
namespace sampde::localplayer {

void reset();

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours
void stay_out();                   // the server puts the player elsewhere now than into the vehicle it wanted it in
void put_at(const ped::Vec3& at);  // there, and out of the vehicle it sits in
void put_on_ground(const ped::Vec3& at);  // on the ground there; `at.z` is for where there is none
// A spawn begins, as SA-MP's CLocalPlayer::Spawn: out of the vehicle the last life sat in, straight onto the spawn
// point, and what was still to be done for the last life is forgotten. The script that spawns puts the player where it
// is and would take that vehicle along: the server got a driver of it at the spawn, a "teleport into a vehicle" (104).
void spawning(const net::SpawnInfo& s);
void set_spawn_info(const net::SpawnInfo& s);  // where the game puts us back after a death
bool dead();                // from our death until the game has put us back
void life_set_by_server();  // the health or armour changes by the server's order

// Every frame among the scripts. Tells the server about deaths, money, the drunk level, weapons and interiors.
void update(bool in_world, net::Session& server);

// Adds what the player ped knows to the state for our sync.
void fill(net::LocalState& s);

}  // namespace sampde::localplayer
