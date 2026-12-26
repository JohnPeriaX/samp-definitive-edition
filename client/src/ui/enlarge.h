#pragma once

#include "ui/txd.h"

// A small picture shown large. SA's sprites are mostly 64x64, and text draws stretch them over the screen: their edges
// become a blur as wide as the picture's own pixels. Here such a picture is made anew for the very pixels it covers:
// edges are as sharp as the screen, soft shades stay soft; shape, place and colours stay the picture's own.
namespace sampde::enlarge {

// The rectangle it fills, in pixels. x0 and y0 are less than 1: the part of the first pixel that is not covered.
struct Place {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool flip_x = false, flip_y = false;
};

// One colour all over (bars and backgrounds): nothing to gain.
bool plain(const txd::Image& picture);

// Stretched at least a little one way, and not shrunk the other.
bool worth_it(const txd::Image& picture, float width, float height);

// `picture` is BGRA8, and so is the answer: what is seen at the middle of every pixel up to the last one of `place`.
txd::Image at_size(const txd::Image& picture, const Place& place);

// The same for a picture that lies on things in the world, `times` as large: its sides still fit each other where it
// repeats itself, and only what is an edge at the first glance is made one: stone, earth and leaves have none.
txd::Image larger(const txd::Image& picture, int times);

}  // namespace sampde::enlarge
