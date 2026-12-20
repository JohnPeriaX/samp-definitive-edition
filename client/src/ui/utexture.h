#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "ui/txd.h"

// Cooked Unreal 4.26 textures (Texture2D) of this game's paks: the largest mip level they hold, as a txd::Image
// (DXT1, DXT3, DXT5, B8G8R8A8 or G8). This game keeps SA's sprites so, e.g. SanAndreas/Textures/txd/T_chit_BC.
namespace sampde::utexture {

// The package's .uasset and .uexp, and its .ubulk when it has one (else null, 0). False, with the reason, when no
// level of a format read here is in them.
bool parse(const uint8_t* uasset, size_t uasset_size, const uint8_t* uexp, size_t uexp_size, const uint8_t* ubulk,
           size_t ubulk_size, txd::Image& out, std::string& why);

}  // namespace sampde::utexture
