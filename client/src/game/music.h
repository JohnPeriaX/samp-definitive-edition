#pragma once

#include <cstdint>

#include "net/bitstream.h"

// The music of a server (PlayAudioStreamForPlayer): a file or a radio station of the net, everywhere or around a place.
// The rules are those of samp.dll 0.3.7-R1 (0x62a00 to 0x62fc0). Game thread only.
namespace sampde::music {

// How loud it is, 0..1. radio: the game's own volume of its music; away: metres to where it plays, radius: how far it goes.
inline float loudness(float radio, bool around, float away, float radius) {
    if (!around) return 0.7f * radio;
    return radius > 0 && away >= 0 && away < radius ? 0.8f * radio * (1 - away / radius) : 0;
}

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours
void reset();                                // the session is over
void update(bool menu);                      // every frame, also while the game's menu is open and its scripts stand still

}  // namespace sampde::music
