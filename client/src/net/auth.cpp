#include "net/auth.h"

#include <array>
#include <cstdint>

#include "net/sha1.h"

namespace sampde::net {
namespace {

// answer = SHA1(challenge), each 32-bit word stored little-endian, XOR this mask.
// Derived from the known pairs and checked against all of them: the 256 of open.mp and
// the 256 of the original samp-server.exe (tools/re/check_auth_algo.py).
constexpr uint8_t kMask[20] = {0x73, 0xA9, 0xB8, 0xB5, 0xC1, 0x8C, 0x1C, 0x1C, 0x1C, 0x1C,
                               0xDA, 0xDB, 0xDC, 0x07, 0xC8, 0xA8, 0x98, 0x01, 0x80, 0x0C};

}  // namespace

std::string auth_answer(const std::string& challenge) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    const std::array<uint32_t, 5> h =
        sha1(reinterpret_cast<const uint8_t*>(challenge.data()), challenge.size());
    std::string out;
    out.reserve(40);
    for (size_t i = 0; i < 20; ++i) {
        const uint8_t v = static_cast<uint8_t>(h[i / 4] >> (8 * (i % 4))) ^ kMask[i];
        out.push_back(kHex[v >> 4]);
        out.push_back(kHex[v & 0xF]);
    }
    return out;
}

}  // namespace sampde::net
