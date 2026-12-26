#pragma once

#include <cstdint>

#include "game/ped.h"
#include "net/bitstream.h"
#include "net/samp.h"

// The camera as the server wants it: a fixed place and a point to look at, moving from one to another, carried by an
// object, behind the player again; and spectating another player or a vehicle, with our own player hidden meanwhile.
// Script commands of the game, so the orders wait for the scripts' turn. Game thread only.
namespace sampde::camera {

void reset();  // the session is over

bool on_event(const net::GameEvent& e);      // CameraPos, CameraLookAt, CameraBehind; false: not ours
bool on_rpc(uint8_t id, net::BitStream in);  // interpolation, an object to follow, and spectating
void spawn();                                // the player spawns: the camera is behind it again

// Every frame among the scripts. spawning: the world's script is about to put the player at its spawn; what the server
// wants of the camera waits for that.
void run(bool spawning);

bool spectating();
bool flies();          // from one place to another, by the server's order
ped::Vec3 position();  // of the camera itself

}  // namespace sampde::camera
