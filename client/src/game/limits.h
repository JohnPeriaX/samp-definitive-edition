#pragma once

// Room for what a SA-MP server puts into the world. The pools of the game are sized for its own story: 50
// different vehicle models, 600 places in the sectors of the map for everything that can move.
namespace sampde::limits {

void install();  // before the game sets its pools up

}  // namespace sampde::limits
