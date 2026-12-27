#pragma once

// The game's clock in milliseconds. Of every frame it counts the whole ones only, so it runs the slower the shorter the
// frames are: at 240 a second it loses 4 %, at 360 28 %, and with it all the game does by it, like the time between two
// shots, a reload, a wait of the scripts. Here the rest of a frame counts in the next one.
namespace sampde::gametime {

bool install();

}  // namespace sampde::gametime
