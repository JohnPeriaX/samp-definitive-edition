#pragma once

#include <cstdint>
#include <string>

#include "game/ped.h"
#include "game/ue.h"

// The bones of this game's characters: their Unreal skeletons, which are SA's by name. Game thread only.
namespace sampde::bones {

// The mesh with bones of an actor: a skeletal one, or a poseable one (both skinned meshes). 0 = none.
uintptr_t skeleton_of(uintptr_t actor);

// Its bone of that name, as most of the bodies have them. The hero and a few others have another name for the chest
// ("Spine1") and the jaw. False: it has none, or no body yet.
bool named(uintptr_t skeleton, const std::string& name, ue::Name& bone);

// Where the bone is now that SA-MP hangs names and texts on: SA's 8, the jaw, or the head of a skeleton without
// one. In the game's metres. False: the ped has no picture yet, or no such bone.
bool head(uintptr_t ped, ped::Vec3& out);

}  // namespace sampde::bones
