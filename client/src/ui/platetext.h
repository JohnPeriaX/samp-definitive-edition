#pragma once

#include <string>

#include "ui/txd.h"

// Letters for number plates that this game has none for: Cyrillic ones, small ones, dashes. A picture like the game's
// own (T_platecharset_BC): white, with their shape as its alpha, in the cells of A..Z and 0..9. Any thread.
namespace sampde::platetext {

// The capitals are lower than the game's in the same cells by this much, to leave room for what stands above and below
// them (Й, g): the quads they go on have to be so much taller.
constexpr float kTaller = 1.65f;

bool draw(const std::wstring& letters, txd::Image& out);  // at most 36; the first in the cell of A

}  // namespace sampde::platetext
