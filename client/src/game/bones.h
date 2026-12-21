#pragma once

#include <cstdint>

#include "game/ped.h"

// The bones of this game's characters: their Unreal skeletons, which are SA's by name. Game thread only.
namespace sampde::bones {

// The mesh with bones of an actor: a skeletal one, or a poseable one (both skinned meshes). 0 = none.
uintptr_t skeleton_of(uintptr_t actor);

// Where the bone is now that SA-MP hangs names and texts on: SA's 8, the jaw, or the head of a skeleton without
// one. In the game's metres. False: the ped has no picture yet, or no such bone.
bool head(uintptr_t ped, ped::Vec3& out);

}  // namespace sampde::bones
