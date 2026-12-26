#pragma once

#include <cstddef>
#include <cstdint>

#include "ui/txd.h"

// A picture as a texture of Unreal: made the way its own importer makes one (ImportBufferAsTexture2D), without the
// file in between, which the game would unpack while it draws nothing: 5 ms for a sign. Compressed pictures stay
// compressed, and the smaller levels a picture has go along: without them it flickers from afar. Game thread only.
namespace sampde::textures {

// The UTexture2D, 0: not taken. Unreal lets it go once nothing uses it. Where the direct way is not there, through the
// importer after all: `in_world` is any object of the world, which it asks for.
uintptr_t make(const txd::Image& image, uintptr_t in_world);

// What it needs of the game, for tests with others in their place.
struct Tools {
    uintptr_t (*create)(int32_t width, int32_t height, int32_t format, uint64_t name);  // UTexture2D::CreateTransient
    void* (*allocate)(size_t size);
    void (*release)(void* memory);
};
uintptr_t make_with(const Tools& tools, const txd::Image& image);

}  // namespace sampde::textures
