#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// RenderWare texture dictionaries (.txd) of the PC game: SA draws its fonts, HUD and sprites from them.
namespace sampde::txd {

enum class Format : uint8_t { BC1, BC2, BC3, BGRA8, BC5 };

struct Image {
    std::string name;  // as in the dictionary, e.g. "font1"
    Format format = Format::BGRA8;
    int width = 0, height = 0;
    uint32_t pitch = 0;         // bytes per row of 4x4 blocks (BCn) or of pixels
    std::vector<uint8_t> data;  // the first mip level
    std::vector<std::vector<uint8_t>> levels;  // the smaller mip levels, each half as large: those the file has (BCn)
    bool alpha = false;         // the dictionary says it has alpha (BC1: cut out where it is 0)
};

// The textures of a .txd file. Ones in formats we do not read are left out.
std::vector<Image> parse(const uint8_t* data, size_t size);

// Turns a BC1/BC2/BC3 image into BGRA8 (its first level), so the GPU can make its smaller levels. False when it
// cannot be read.
bool to_bgra(Image& image);

// Halves a BGRA8 image (2x2 boxes) while it is larger than `side` either way.
void shrink_to(Image& image, int side);

// Makes the smaller levels of a BGRA8 image, down to one pixel (2x2 boxes, a colour counts as much as its alpha).
void add_levels(Image& image);

}  // namespace sampde::txd
