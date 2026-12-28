#pragma once

#include <cstdint>

#include "net/bitstream.h"
#include "net/samp.h"

// The pickups of the server: the game's own, of the type the server gives, so that they turn, give what they give
// and come back like in SA-MP. The server hears of each one we pick up. Game thread only.
namespace sampde::pickups {

bool on_rpc(uint8_t id, const net::BitStream& data);  // true: one of its RPCs
void update(net::Session& session);                   // every frame while the scripts run
void reset();                                         // the session is over: they go in the next update
void pictured(uintptr_t object, uintptr_t actor);     // the game has just given a pickup's object this actor
bool install();                                       // the game leaves its own pickups out, and the server's alone

}  // namespace sampde::pickups
