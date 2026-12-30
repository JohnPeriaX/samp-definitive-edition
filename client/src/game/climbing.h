#pragma once

#include "game/ped.h"

// Whoever catches a ledge is taken the last 30 cm to it within a single frame, however short that is: at 360 frames a second
// with 500 km/h. A server that hears of that very frame takes the player for a cheat and throws them out. For a longer way
// the game has a limit of its own; here it counts for the last bit as well, which then takes a few hundredths of a second.
namespace sampde::climbing {

// Metres per tick (1/50 s). ledge: the speed of what is climbed, a boat or a lift.
ped::Vec3 bounded(const ped::Vec3& speed, const ped::Vec3& ledge);

bool install();

}  // namespace sampde::climbing
