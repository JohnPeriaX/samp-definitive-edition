#pragma once

#include <cstdint>

// Of the plain models of its map this game only says that they are loaded: the mesh comes with the part of the map that
// has it, and goes with that part. An object that a script makes of such a model is solid then, but there is nothing to
// show it with while no such part is there: fences, trees and crates of a server one walks into and does not see. Such a
// model is loaded here as any other is.
namespace sampde::realload {

bool install();
void missed(uintptr_t object);  // the game has nothing to show this object with now; called every frame it is so
void update();                  // every turn of the scripts

}  // namespace sampde::realload
