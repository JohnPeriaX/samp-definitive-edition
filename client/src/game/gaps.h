#pragma once

#include <cstdint>

// Places this game's map draws nothing at, though it has the mesh for them: the actor stands there with an empty
// component. One is the ground of a junction in San Fierro: the road ends, and there is the sea far below. The mesh is
// put into such a component when its map comes. Game thread only.
namespace sampde::gaps {

void shown(uintptr_t level);  // a map is to be seen from the next frame on
void update();                // every frame

}  // namespace sampde::gaps
