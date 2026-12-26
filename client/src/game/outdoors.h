#pragma once

// The noise of a city and the wind outside. PlayerPlaySound with the number 1 turns them off for a player, 0 on again: for
// the sounds of the weather alone the player is in a room meanwhile (samp.dll 0.3.7 from R2 on; R5 0xa5e4e around the
// game's 0x505a00). Game thread.
namespace sampde::outdoors {

bool install();
void hear(bool on);

}  // namespace sampde::outdoors
