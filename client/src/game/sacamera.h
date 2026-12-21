#pragma once

// The camera moves and stands as SA-MP players know it, not as this game has it: on foot straight behind the player and
// turned by the mouse alone, behind a vehicle as in the old game (followcam.h), for its passengers too.
namespace sampde::sacamera {

void install();

// Every frame of a session, among the scripts. Until the first one the cameras are the game's own.
void update();

}  // namespace sampde::sacamera
