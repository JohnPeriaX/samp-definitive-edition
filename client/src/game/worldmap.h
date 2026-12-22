#pragma once

// The game's map as Unreal streams it: the outside round the camera, or the rooms of the interior it is in. An interior
// of a server's lies where the game has no room: it took such a place for the outside, showed what is there (nothing,
// under the sky's light), forgot the town the player came from and loaded it again on the way out.
namespace sampde::worldmap {

void install();  // before the game's first world
void update();   // every frame

}  // namespace sampde::worldmap
