#pragma once

#include <cstddef>
#include <cstdint>

// Room for what a SA-MP server puts into the world. The pools of the game are sized for its own story: 50
// different vehicle models, 600 places in the sectors of the map for everything that can move.
namespace sampde::limits {

void install();  // before the game sets its pools up

// Memory the game may free itself: from its allocator (FMalloc). nullptr: there is none.
uint8_t* allocate(size_t size);
void release(uint8_t* memory);

}  // namespace sampde::limits
