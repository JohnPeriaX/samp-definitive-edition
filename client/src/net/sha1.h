#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace sampde::net {

// The five words of the SHA-1 of `data`, the first word first; as bytes each goes high byte first.
std::array<uint32_t, 5> sha1(const uint8_t* data, size_t size);

}  // namespace sampde::net
