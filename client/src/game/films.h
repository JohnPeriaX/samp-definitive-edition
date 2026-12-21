#pragma once

#include <cstdint>

// The films of the game. SA-MP shows none.
namespace sampde::films {

// Closes every media player of the game that is open, for a while after the new game started: the legal screens play
// the Rockstar logo's film (a spray can paints it, and is heard), the fast start does not wait for its end, and the
// film went on behind the loading into the game. `started_ms` = when the new game started, 0 = not yet. Game thread.
void tick(uint64_t now_ms, uint64_t started_ms);
int closed();  // how many were closed

}  // namespace sampde::films
