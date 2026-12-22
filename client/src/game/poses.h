#pragma once

#include <cstdint>

// How a cuffed player and one who carries something hold their arms (SetPlayerSpecialAction 24 and 25). The game has no
// animation for them: samp.dll sets the bones of the ped anew in every frame, and so does this.
namespace sampde::poses {

enum class Pose : uint8_t { none, cuffed, carrying };

// After the ped's ProcessControl: its bones are worked out by then and not drawn yet.
void bend(uintptr_t ped, Pose pose);

void set_own(Pose pose);  // this client's player, see remote.cpp for the others
Pose own();

}  // namespace sampde::poses
