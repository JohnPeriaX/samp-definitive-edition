#pragma once

#include <windows.h>

#include <cstdint>

#include "game/ped.h"

// The mark the player puts on the map of the game's menu.
namespace sampde::mapmark {

bool install();

void update(bool menu);  // once a turn of the game's loop: whether its menu is open, in a session

// A message on its way to the game. True: it was changed, so that a quick second click is a click too.
bool mend(MSG& msg);

// The player has put the mark somewhere since the last time: true, and where. SA-MP tells the server of each.
bool put(ped::Vec3& at);

namespace detail {
// Another float constant in a blueprint's code, if `from` is there exactly once.
bool swap_constant(uint8_t* code, int size, float from, float to);
}

}  // namespace sampde::mapmark
