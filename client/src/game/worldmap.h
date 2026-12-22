#pragma once

#include <cstdint>

// The game's map as Unreal streams it: the outside round the camera, or the rooms of the interior it is in. An interior
// of a server's lies where the game has no room: it took such a place for the outside, showed what is there (nothing,
// under the sky's light), forgot the town the player came from and loaded it again on the way out.
namespace sampde::worldmap {

void install();  // before the game's first world
void update();   // every frame

struct Interior {
    uintptr_t map = 0;  // the object that streams the map; 0: the player is outside, or in no session
    int32_t number = 0;
    bool sea = false;  // the sea is seen from there
};
Interior interior();  // the one the map is shown for

}  // namespace sampde::worldmap
