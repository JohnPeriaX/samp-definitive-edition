#pragma once

#include <cstdint>
#include <string>

#include "ui/txd.h"

// The pictures of SetObjectMaterialText, as samp.dll 0.3.7 makes them (D3DXCreateFont and DrawText there, the same
// GDI fonts here) but with twice the pixels. Any thread.
namespace sampde::signtext {

struct Text {
    uint8_t size = 0;  // OBJECT_MATERIAL_SIZE_*: 10 (32x32) ... 140 (512x512)
    std::string font;
    int font_size = 0;
    bool bold = false;
    uint32_t colour = 0xFFFFFFFF, back = 0;  // ARGB; back 0: see-through
    uint8_t align = 0;                       // 0 left, 1 in the middle both ways, 2 right
    std::string text;                        // server code page, {RRGGBB} codes, lines end in \n
};

bool size_of(uint8_t size, int& width, int& height);  // false: no such size
bool draw(const Text& text, txd::Image& out);         // BGRA8

}  // namespace sampde::signtext
