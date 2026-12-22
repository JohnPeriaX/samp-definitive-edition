#pragma once

#include <cstdint>

#include "game/actrules.h"
#include "net/bitstream.h"

// What players wear (SetPlayerAttachedObject, ten slots each): on a bone of the ped's skeleton, as samp.dll puts it
// there (0x100aae50): the bones are the ped nodes of SA (1 = upper torso ... 18 = jaw). This client's player too.
// Game thread only.
namespace sampde::worn {

bool on_rpc(uint8_t id, const net::BitStream& data);  // true: one of its RPCs

using PlayerHandle = int32_t (*)(int player);  // the ped of another player here, -1 = none
void update(int me, PlayerHandle handle_of);  // every frame while the scripts run; me: our player's id

constexpr int kOwn = -1;  // this client's player, whatever its id
void hold(int player, const acting::Thing* thing);  // in the right hand, null: nothing

void gone(int player);  // streamed out or left: what it wore goes (the server sends it again when it comes back)
void reset();           // the session is over: everything goes in the next update

}  // namespace sampde::worn
