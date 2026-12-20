#pragma once

#include <cstdint>

#include "game/ped.h"
#include "net/bitstream.h"
#include "net/samp.h"

// The camera as the server wants it: a fixed place and a point to look at, moving from one to another, behind the
// player again; and spectating another player or a vehicle, with our own player hidden meanwhile. Script commands of
// the game, so the orders wait for the scripts' turn. Game thread only.
namespace sampde::camera {

void reset();  // the session is over

bool on_event(const net::GameEvent& e);      // CameraPos, CameraLookAt, CameraBehind; false: not ours
bool on_rpc(uint8_t id, net::BitStream in);  // interpolation and spectating

// Every frame among the scripts.
void run();

bool spectating();
ped::Vec3 position();  // of the camera itself

}  // namespace sampde::camera
