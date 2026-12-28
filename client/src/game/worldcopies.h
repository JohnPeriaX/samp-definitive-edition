#pragma once

#include <cstdint>

// The ground near the player is a part of the town that the game loads when one comes near. Before it asks for the part
// it wants the far copies of all the parts of that quarter, to have something to show in place of the quarter's own copy;
// as long as one of them is missing the player stands on the coarse ground of the quarter. Its order for the copies can
// lose its answer, and the game never repeats an order that it still holds for open: then the ground stayed coarse until
// the player came near another quarter.
namespace sampde::worldcopies {

// After each turn of the game's streaming in the outside. `at`: where it streamed for, centimetres, Unreal's axes.
void update(uintptr_t map, const float* at);
// Parts so near that the game must want them, and has not even asked for.
int not_asked(uintptr_t map, const float* at);
void forget();  // another place
void install();

}  // namespace sampde::worldcopies
