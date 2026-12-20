#pragma once

#include "ui/overlay.h"

// The loading screen: covers the game from its first frame (legal screens, logo animation, black world load) until we
// are on the server. SA-MP's layout with the loading pictures and the logo of the game itself.
namespace sampde::loading {

void enable();  // before the first frame

// What the game has reached, in this order. Game thread; safe to repeat.
void engine_ready();     // the game instance is there
void world_started();    // the new game was started
void script_ready();     // our MAIN script runs; from now on wait for a visible picture
enum class Net { Connecting, Joining, Joined, Failed };
void network(Net state);

// True once the world is on the screen (or there is no loading screen): time to connect.
bool scene_ready();
// True once the loading screen is gone or fading: the game and our HUD have the screen and the keys.
bool finished();
// The loading screen is switched on and not yet taken away: the picture of the game is, or will be, behind it.
bool covering();

// Render thread.
bool wants_visibility();
void draw(const overlay::Frame& f);

}  // namespace sampde::loading
