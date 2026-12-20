#include "ui/png.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace sampde::png {
namespace {

uint32_t crc(const uint8_t* data, size_t size) {
    static const std::array<uint32_t, 256> table = [] {
        std::array<uint32_t, 256> t{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320 ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    uint32_t c = 0xFFFFFFFF;
    for (size_t i = 0; i < size; ++i) c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}

void put32(std::vector<uint8_t>& out, uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(v >> shift));
}

void chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& body) {
    put32(out, static_cast<uint32_t>(body.size()));
    const size_t at = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), body.begin(), body.end());
    put32(out, crc(&out[at], out.size() - at));
}

}  // namespace

std::vector<uint8_t> encode(const txd::Image& image) {
    std::vector<uint8_t> out;
    const size_t w = static_cast<size_t>(std::max(image.width, 0)), h = static_cast<size_t>(std::max(image.height, 0));
    const size_t pitch = image.pitch ? image.pitch : w * 4;
    if (image.format != txd::Format::BGRA8 || !w || !h || pitch < w * 4 || image.data.size() < pitch * (h - 1) + w * 4) return out;

    std::vector<uint8_t> raw((w * 4 + 1) * h);
    for (size_t y = 0; y < h; ++y) {
        uint8_t* to = &raw[y * (w * 4 + 1)];
        *to++ = 0;  // no filter
        const uint8_t* from = &image.data[y * pitch];
        for (size_t x = 0; x < w; ++x, to += 4, from += 4) {
            to[0] = from[2];
            to[1] = from[1];
            to[2] = from[0];
            to[3] = from[3];
        }
    }

    std::vector<uint8_t> body;
    put32(body, static_cast<uint32_t>(w));
    put32(body, static_cast<uint32_t>(h));
    body.insert(body.end(), {8, 6, 0, 0, 0});  // 8 bits, RGBA
    const uint8_t signature[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    out.assign(signature, signature + sizeof(signature));
    chunk(out, "IHDR", body);

    body.assign({0x78, 0x01});  // zlib, blocks stored as they are
    uint32_t a = 1, b = 0;
    for (size_t at = 0; at < raw.size();) {
        const size_t n = std::min<size_t>(raw.size() - at, 65535);
        body.push_back(at + n == raw.size() ? 1 : 0);
        const uint16_t len = static_cast<uint16_t>(n);
        body.push_back(static_cast<uint8_t>(len));
        body.push_back(static_cast<uint8_t>(len >> 8));
        body.push_back(static_cast<uint8_t>(~len));
        body.push_back(static_cast<uint8_t>(static_cast<uint16_t>(~len) >> 8));
        body.insert(body.end(), raw.begin() + static_cast<ptrdiff_t>(at), raw.begin() + static_cast<ptrdiff_t>(at + n));
        for (size_t i = at; i < at + n; ++i) {
            a = (a + raw[i]) % 65521;
            b = (b + a) % 65521;
        }
        at += n;
    }
    put32(body, b << 16 | a);
    chunk(out, "IDAT", body);
    chunk(out, "IEND", {});
    return out;
}

}  // namespace sampde::png
