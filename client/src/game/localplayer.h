#pragma once

#include <cstdint>

#include "net/bitstream.h"
#include "net/samp.h"

// This client's own player and vehicles: what the server wants it to do, and what it does by itself that the
// server has to know. Game thread only.
namespace sampde::localplayer {

void reset();

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours
void get_out();  // of the vehicle at once, the server moves the player somewhere else
void set_spawn_info(const net::SpawnInfo& s);  // where the game puts us back after a death
bool dead();
void life_set_by_server();  // the health or armour the server sends is no hurt to report  // from our death until the game has put us back

// Every frame among the scripts. Tells the server about deaths, money, the drunk level, weapons and interiors.
void update(bool in_world, net::Session& server);

// Adds what the player ped knows to the state for our sync.
void fill(net::LocalState& s);

}  // namespace sampde::localplayer
