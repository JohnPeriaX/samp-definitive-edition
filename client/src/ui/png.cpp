#include "ui/png.h"

#include <emmintrin.h>

#include <algorithm>
#include <array>
#include <cstring>

namespace sampde::png {
namespace {

// Both sums go over the whole picture: a sign's has two megabytes. CRC-32 eight bytes at a time.
uint32_t crc(const uint8_t* data, size_t size) {
    static const std::array<std::array<uint32_t, 256>, 8> table = [] {
        std::array<std::array<uint32_t, 256>, 8> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320 ^ (c >> 1) : c >> 1;
            t[0][i] = c;
        }
        for (uint32_t i = 0; i < 256; ++i)
            for (size_t k = 1; k < 8; ++k) t[k][i] = t[0][t[k - 1][i] & 0xFF] ^ (t[k - 1][i] >> 8);
        return t;
    }();
    uint32_t c = 0xFFFFFFFF;
    for (; size >= 8; data += 8, size -= 8) {
        uint32_t low = 0, high = 0;
        memcpy(&low, data, 4);
        memcpy(&high, data + 4, 4);
        low ^= c;
        c = table[7][low & 0xFF] ^ table[6][low >> 8 & 0xFF] ^ table[5][low >> 16 & 0xFF] ^ table[4][low >> 24] ^
            table[3][high & 0xFF] ^ table[2][high >> 8 & 0xFF] ^ table[1][high >> 16 & 0xFF] ^ table[0][high >> 24];
    }
    for (; size; ++data, --size) c = table[0][(c ^ *data) & 0xFF] ^ (c >> 8);
    return ~c;
}

struct Adler {
    uint32_t a = 1, b = 0;
    void add(const uint8_t* data, size_t size) {
        const __m128i zero = _mm_setzero_si128();
        const __m128i first = _mm_setr_epi16(16, 15, 14, 13, 12, 11, 10, 9), second = _mm_setr_epi16(8, 7, 6, 5, 4, 3, 2, 1);
        while (size) {
            size_t n = std::min<size_t>(size, 5552);  // as many as fit in 32 bits before the remainder is taken
            size -= n;
            __m128i sums = zero, before = zero, weighed = zero;  // of the bytes; of the sums before each 16; within them
            const size_t blocks = n / 16;
            for (size_t i = 0; i < blocks; ++i, data += 16) {
                const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(data));
                before = _mm_add_epi32(before, sums);
                sums = _mm_add_epi32(sums, _mm_sad_epu8(v, zero));
                weighed = _mm_add_epi32(weighed, _mm_madd_epi16(_mm_unpacklo_epi8(v, zero), first));
                weighed = _mm_add_epi32(weighed, _mm_madd_epi16(_mm_unpackhi_epi8(v, zero), second));
            }
            const auto total = [](__m128i v) {
                alignas(16) uint32_t part[4];
                _mm_store_si128(reinterpret_cast<__m128i*>(part), v);
                return part[0] + part[1] + part[2] + part[3];
            };
            b += static_cast<uint32_t>(blocks * 16) * a + 16 * total(before) + total(weighed);
            a += total(sums);
            for (n -= blocks * 16; n; ++data, --n) {
                a += *data;
                b += a;
            }
            a %= 65521;
            b %= 65521;
        }
    }
};

uint8_t* put32(uint8_t* to, uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) *to++ = static_cast<uint8_t>(v >> shift);
    return to;
}

// Length and name; the body follows, then `close`.
uint8_t* open(uint8_t* to, const char* type, size_t size) {
    to = put32(to, static_cast<uint32_t>(size));
    memcpy(to, type, 4);
    return to + 4;
}

uint8_t* close(uint8_t* to, size_t size) { return put32(to, crc(to - size - 4, size + 4)); }

}  // namespace

std::vector<uint8_t> encode(const txd::Image& image) {
    std::vector<uint8_t> out;
    const size_t w = static_cast<size_t>(std::max(image.width, 0)), h = static_cast<size_t>(std::max(image.height, 0));
    const size_t pitch = image.pitch ? image.pitch : w * 4, line = w * 4 + 1;
    constexpr size_t kMostStored = 65535;  // bytes of a block
    if (image.format != txd::Format::BGRA8 || !w || !h || line > kMostStored || pitch < w * 4 ||
        image.data.size() < pitch * (h - 1) + w * 4)
        return out;

    const size_t lines = kMostStored / line, blocks = (h + lines - 1) / lines;  // whole lines in each block
    const size_t size = 2 + blocks * 5 + line * h + 4;                          // zlib, blocks stored as they are
    out.resize(8 + (12 + 13) + (12 + size) + 12);
    uint8_t* to = out.data();
    constexpr uint8_t kSignature[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    memcpy(to, kSignature, sizeof(kSignature));
    to = open(to + sizeof(kSignature), "IHDR", 13);
    to = put32(put32(to, static_cast<uint32_t>(w)), static_cast<uint32_t>(h));
    constexpr uint8_t kKind[] = {8, 6, 0, 0, 0};  // 8 bits, RGBA
    memcpy(to, kKind, sizeof(kKind));
    to = close(to + sizeof(kKind), 13);

    to = open(to, "IDAT", size);
    *to++ = 0x78;
    *to++ = 0x01;
    Adler sum;
    for (size_t y = 0; y < h;) {
        const size_t n = std::min(lines, h - y);
        const uint16_t length = static_cast<uint16_t>(n * line), other = static_cast<uint16_t>(~length);
        *to++ = y + n == h ? 1 : 0;
        memcpy(to, &length, 2);
        memcpy(to + 2, &other, 2);
        to += 4;
        const uint8_t* const block = to;
        for (size_t i = 0; i < n; ++i, ++y) {
            *to++ = 0;  // no filter
            const uint8_t* from = &image.data[y * pitch];
            for (size_t x = 0; x < w; ++x, to += 4, from += 4) {
                uint32_t v = 0;
                memcpy(&v, from, 4);
                v = (v & 0xFF00FF00) | (v >> 16 & 0xFF) | (v & 0xFF) << 16;
                memcpy(to, &v, 4);
            }
        }
        sum.add(block, n * line);
    }
    to = put32(to, sum.b << 16 | sum.a);
    to = close(to, size);
    close(open(to, "IEND", 0), 0);
    return out;
}

}  // namespace sampde::png
