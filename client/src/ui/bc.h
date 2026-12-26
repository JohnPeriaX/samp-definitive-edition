#pragma once

#include "ui/txd.h"

// Pictures in the blocks a GPU reads: a quarter or an eighth of the memory.
namespace sampde::bc {

// A BGRA8 picture and its levels: BC1, or BC3 where it has an alpha. False (and unchanged) for another format, or a size
// that is no multiple of 4.
bool pack(txd::Image& image);

}  // namespace sampde::bc
