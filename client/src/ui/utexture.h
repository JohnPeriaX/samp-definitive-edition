#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "ui/txd.h"

// Cooked Unreal 4.26 textures (Texture2D) of this game's paks: the largest mip level they hold, as a txd::Image
// (DXT1, DXT3, DXT5, B8G8R8A8 or G8). This game keeps SA's sprites so, e.g. SanAndreas/Textures/txd/T_chit_BC.
namespace sampde::utexture {

// The package's .uasset and .uexp, and its .ubulk when it has one (else null, 0). False, with the reason, when no
// level of a format read here is in them.
bool parse(const uint8_t* uasset, size_t uasset_size, const uint8_t* uexp, size_t uexp_size, const uint8_t* ubulk,
           size_t ubulk_size, txd::Image& out, std::string& why);

// Reads part of the package's .ubulk; false: it cannot.
using ReadBulk = std::function<bool(uint64_t from, uint64_t size, std::vector<uint8_t>& out)>;
// The largest level of at most `most` pixels on its longer side, with all the smaller ones when it is compressed
// (Image::levels); of the .ubulk only those are read. Reads PF_BC5 as well: two channels, for the bumps of a surface.
bool levels(const std::vector<uint8_t>& uasset, const std::vector<uint8_t>& uexp, int most, const ReadBulk& bulk,
            txd::Image& out, std::string& why);

}  // namespace sampde::utexture
