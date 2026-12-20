#pragma once

#include <cstdint>
#include <vector>

#include "ui/txd.h"

// A BGRA8 picture as a .png file in memory, its pixels stored uncompressed: for handing pictures to Unreal, which
// reads files only. Empty: not a BGRA8 picture.
namespace sampde::png {

std::vector<uint8_t> encode(const txd::Image& image);

}  // namespace sampde::png
