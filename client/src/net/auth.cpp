#include "net/auth.h"

#include <array>
#include <bit>
#include <cstdint>
#include <vector>

namespace sampde::net {
namespace {

// answer = SHA1(challenge), each 32-bit word stored little-endian, XOR this mask.
// Derived from the known pairs and checked against all of them: the 256 of open.mp and
// the 256 of the original samp-server.exe (tools/re/check_auth_algo.py).
constexpr uint8_t kMask[20] = {0x73, 0xA9, 0xB8, 0xB5, 0xC1, 0x8C, 0x1C, 0x1C, 0x1C, 0x1C,
                               0xDA, 0xDB, 0xDC, 0x07, 0xC8, 0xA8, 0x98, 0x01, 0x80, 0x0C};

std::array<uint32_t, 5> sha1(const std::string& text) {
    std::vector<uint8_t> msg(text.begin(), text.end());
    const uint64_t bit_length = static_cast<uint64_t>(msg.size()) * 8;
    msg.push_back(0x80);
    while (msg.size() % 64 != 56) msg.push_back(0);
    for (int shift = 56; shift >= 0; shift -= 8) msg.push_back(static_cast<uint8_t>(bit_length >> shift));

    std::array<uint32_t, 5> h = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    for (size_t block = 0; block < msg.size(); block += 64) {
        uint32_t w[80];
        for (size_t i = 0; i < 16; ++i) {
            const uint8_t* p = &msg[block + i * 4];
            w[i] = uint32_t{p[0]} << 24 | uint32_t{p[1]} << 16 | uint32_t{p[2]} << 8 | uint32_t{p[3]};
        }
        for (size_t i = 16; i < 80; ++i) w[i] = std::rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

        auto [a, b, c, d, e] = h;
        for (size_t i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20) {
                f = (b & c) | (~b & d);
                k = 0x5A827999;
            } else if (i < 40) {
                f = b ^ c ^ d;
                k = 0x6ED9EBA1;
            } else if (i < 60) {
                f = (b & c) | (b & d) | (c & d);
                k = 0x8F1BBCDC;
            } else {
                f = b ^ c ^ d;
                k = 0xCA62C1D6;
            }
            const uint32_t next = std::rotl(a, 5) + f + e + k + w[i];
            e = d;
            d = c;
            c = std::rotl(b, 30);
            b = a;
            a = next;
        }
        h[0] += a;
        h[1] += b;
        h[2] += c;
        h[3] += d;
        h[4] += e;
    }
    return h;
}

}  // namespace

std::string auth_answer(const std::string& challenge) {
    static constexpr char kHex[] = "0123456789ABCDEF";
    const std::array<uint32_t, 5> h = sha1(challenge);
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
