#include "ui/txd.h"

#include <algorithm>
#include <cstring>

namespace sampde::txd {
namespace {

constexpr uint32_t kStruct = 0x01;
constexpr uint32_t kTextureNative = 0x15;
constexpr uint32_t kDictionary = 0x16;

constexpr uint32_t kDxt1 = 0x31545844, kDxt3 = 0x33545844, kDxt5 = 0x35545844;  // FOURCC
constexpr uint32_t kRasterMask = 0x0f00;
constexpr uint32_t kRaster1555 = 0x0100, kRaster565 = 0x0200, kRaster4444 = 0x0300, kRasterLum8 = 0x0400,
                   kRaster8888 = 0x0500, kRaster888 = 0x0600, kRaster555 = 0x0a00;
constexpr uint32_t kRasterPal8 = 0x2000, kRasterPal4 = 0x4000;

struct Chunk {
    uint32_t type = 0, size = 0;
    size_t body = 0;
};

template <typename T>
T get(const uint8_t* p) {
    T v;
    memcpy(&v, p, sizeof(T));
    return v;
}

bool chunk_at(const uint8_t* d, size_t end, size_t at, Chunk& c) {
    if (at + 12 > end) return false;
    c.type = get<uint32_t>(d + at);
    c.size = get<uint32_t>(d + at + 4);
    c.body = at + 12;
    return c.size <= end - c.body;
}

uint8_t widen(uint32_t v, int bits) { return static_cast<uint8_t>(v * 255 / ((1u << bits) - 1)); }

void put(Image& out, size_t i, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    uint8_t* p = &out.data[i * 4];
    p[0] = b;
    p[1] = g;
    p[2] = r;
    p[3] = a;
}

// The first level, then those after it while they are whole: level i is (w >> i) x (h >> i), at least a block.
bool compressed(Image& out, Format f, uint32_t block, const uint8_t* px, uint32_t bytes, const uint8_t* end, int levels) {
    const uint32_t bw = (static_cast<uint32_t>(out.width) + 3) / 4, bh = (static_cast<uint32_t>(out.height) + 3) / 4;
    const size_t need = static_cast<size_t>(bw) * bh * block;
    if (bytes < need) return false;
    out.format = f;
    out.pitch = bw * block;
    out.data.assign(px, px + need);
    const uint8_t* at = px + bytes;
    for (int i = 1; i < levels; ++i) {
        const uint32_t w = std::max(1u, static_cast<uint32_t>(out.width) >> i);
        const uint32_t h = std::max(1u, static_cast<uint32_t>(out.height) >> i);
        const size_t level_need = static_cast<size_t>((w + 3) / 4) * ((h + 3) / 4) * block;
        if (end - at < 4) break;
        const uint32_t level_bytes = get<uint32_t>(at);
        at += 4;
        if (level_bytes < level_need || static_cast<size_t>(end - at) < level_bytes) break;
        out.levels.emplace_back(at, at + level_need);
        at += level_bytes;
        if (w == 1 && h == 1) break;
    }
    return true;
}

// D3D8 / D3D9 native texture: platform, filter, name[32], mask[32], raster format, D3D format (D3D8: has alpha),
// width, height, depth, levels, raster type, flags (D3D8: the DXT kind); a palette; then the levels.
bool native(const uint8_t* d, size_t size, Image& out) {
    if (size < 88) return false;
    const uint32_t platform = get<uint32_t>(d);
    if (platform != 8 && platform != 9) return false;
    char name[33] = {};
    memcpy(name, d + 8, 32);
    out.name = name;
    const uint32_t raster = get<uint32_t>(d + 72);
    const uint32_t format = get<uint32_t>(d + 76);
    out.width = get<uint16_t>(d + 80);
    out.height = get<uint16_t>(d + 82);
    const uint8_t dxt8 = d[87];  // D3D8 only
    const int levels = std::max<int>(1, d[85]);
    out.alpha = platform == 9 ? (d[87] & 1) != 0 : get<uint32_t>(d + 76) != 0;
    if (out.width <= 0 || out.height <= 0) return false;

    size_t at = 88;
    const uint8_t* palette = nullptr;
    size_t colours = 0;
    if (raster & kRasterPal8) colours = 256;
    if (raster & kRasterPal4) colours = 32;  // RW keeps 32 entries for 4-bit palettes
    if (colours) {
        if (at + colours * 4 > size) return false;
        palette = d + at;
        at += colours * 4;
    }
    if (at + 4 > size) return false;
    const uint32_t bytes = get<uint32_t>(d + at);
    at += 4;
    if (bytes > size - at) return false;
    const uint8_t* px = d + at;

    const uint8_t* end = d + size;
    if (platform == 9 && format == kDxt1) return compressed(out, Format::BC1, 8, px, bytes, end, levels);
    if (platform == 9 && format == kDxt3) return compressed(out, Format::BC2, 16, px, bytes, end, levels);
    if (platform == 9 && format == kDxt5) return compressed(out, Format::BC3, 16, px, bytes, end, levels);
    if (platform == 8 && dxt8 == 1) return compressed(out, Format::BC1, 8, px, bytes, end, levels);
    if (platform == 8 && dxt8 == 3) return compressed(out, Format::BC2, 16, px, bytes, end, levels);
    if (platform == 8 && dxt8 == 5) return compressed(out, Format::BC3, 16, px, bytes, end, levels);

    const size_t n = static_cast<size_t>(out.width) * out.height;
    out.format = Format::BGRA8;
    out.pitch = static_cast<uint32_t>(out.width) * 4;
    out.data.assign(n * 4, 0);
    if (palette) {
        if (colours != 256 || bytes < n) return false;  // 4-bit palettes: not in the files we read
        for (size_t i = 0; i < n; ++i) {
            const uint8_t* c = palette + static_cast<size_t>(px[i]) * 4;  // R G B A
            put(out, i, c[0], c[1], c[2], c[3]);
        }
        return true;
    }
    const uint32_t kind = raster & kRasterMask;
    const size_t per = (kind == kRaster8888 || kind == kRaster888) ? 4 : kind == kRasterLum8 ? 1 : 2;
    if (bytes < n * per) return false;
    for (size_t i = 0; i < n; ++i) {
        const uint8_t* p = px + i * per;
        const uint32_t v = per == 2 ? get<uint16_t>(p) : 0;
        switch (kind) {
        case kRaster8888:
            put(out, i, p[2], p[1], p[0], p[3]);
            break;
        case kRaster888:
            put(out, i, p[2], p[1], p[0], 255);
            break;
        case kRasterLum8:
            put(out, i, p[0], p[0], p[0], 255);
            break;
        case kRaster565:
            put(out, i, widen(v >> 11 & 31, 5), widen(v >> 5 & 63, 6), widen(v & 31, 5), 255);
            break;
        case kRaster1555:
            put(out, i, widen(v >> 10 & 31, 5), widen(v >> 5 & 31, 5), widen(v & 31, 5), (v & 0x8000) ? 255 : 0);
            break;
        case kRaster555:
            put(out, i, widen(v >> 10 & 31, 5), widen(v >> 5 & 31, 5), widen(v & 31, 5), 255);
            break;
        case kRaster4444:
            put(out, i, widen(v >> 8 & 15, 4), widen(v >> 4 & 15, 4), widen(v & 15, 4), widen(v >> 12 & 15, 4));
            break;
        default:
            return false;
        }
    }
    return true;
}

}  // namespace

std::vector<Image> parse(const uint8_t* data, size_t size) {
    std::vector<Image> out;
    Chunk dict;
    if (!data || !chunk_at(data, size, 0, dict) || dict.type != kDictionary) return out;
    const size_t end = dict.body + dict.size;
    Chunk c;
    for (size_t at = dict.body; chunk_at(data, end, at, c); at = c.body + c.size) {
        if (c.type != kTextureNative) continue;
        Chunk s;
        if (!chunk_at(data, c.body + c.size, c.body, s) || s.type != kStruct) continue;
        Image image;
        if (native(data + s.body, s.size, image)) out.push_back(std::move(image));
    }
    return out;
}

namespace {

// The 16 colours of a BC1 colour block (also the colour half of BC2 and BC3), BGRA. `four` forces the 4-colour mode,
// which BC2 and BC3 always use.
void bc_colours(const uint8_t* b, bool four, uint8_t (&out)[16][4]) {
    const uint16_t c0 = static_cast<uint16_t>(b[0] | b[1] << 8), c1 = static_cast<uint16_t>(b[2] | b[3] << 8);
    uint8_t p[4][4];  // B, G, R, A
    auto unpack = [](uint16_t c, uint8_t* to) {
        to[0] = widen(c & 31, 5);
        to[1] = widen((c >> 5) & 63, 6);
        to[2] = widen(c >> 11, 5);
        to[3] = 255;
    };
    unpack(c0, p[0]);
    unpack(c1, p[1]);
    for (int i = 0; i < 3; ++i) {
        if (four || c0 > c1) {
            p[2][i] = static_cast<uint8_t>((2 * p[0][i] + p[1][i] + 1) / 3);
            p[3][i] = static_cast<uint8_t>((p[0][i] + 2 * p[1][i] + 1) / 3);
        } else {
            p[2][i] = static_cast<uint8_t>((p[0][i] + p[1][i]) / 2);
            p[3][i] = 0;
        }
    }
    p[2][3] = 255;
    p[3][3] = four || c0 > c1 ? 255 : 0;
    const uint32_t bits = get<uint32_t>(b + 4);
    for (int i = 0; i < 16; ++i) memcpy(out[i], p[(bits >> (2 * i)) & 3], 4);
}

// The 16 alphas of a BC3 alpha block.
void bc3_alphas(const uint8_t* b, uint8_t (&out)[16]) {
    uint8_t a[8] = {b[0], b[1]};
    if (a[0] > a[1]) {
        for (int i = 1; i < 7; ++i) a[i + 1] = static_cast<uint8_t>(((7 - i) * a[0] + i * a[1] + 3) / 7);
    } else {
        for (int i = 1; i < 5; ++i) a[i + 1] = static_cast<uint8_t>(((5 - i) * a[0] + i * a[1] + 2) / 5);
        a[6] = 0;
        a[7] = 255;
    }
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= static_cast<uint64_t>(b[2 + i]) << (8 * i);
    for (int i = 0; i < 16; ++i) out[i] = a[(bits >> (3 * i)) & 7];
}

}  // namespace

bool to_bgra(Image& image) {
    if (image.format == Format::BGRA8) return true;
    const int w = image.width, h = image.height;
    if (w <= 0 || h <= 0 || w % 4 || h % 4) return false;
    const size_t block = image.format == Format::BC1 ? 8 : 16, across = static_cast<size_t>(w) / 4;
    if (image.data.size() < across * (static_cast<size_t>(h) / 4) * block) return false;
    std::vector<uint8_t> out(static_cast<size_t>(w) * h * 4);
    for (int by = 0; by < h / 4; ++by) {
        for (size_t bx = 0; bx < across; ++bx) {
            const uint8_t* b = image.data.data() + (by * across + bx) * block;
            uint8_t colours[16][4], alphas[16];
            bc_colours(b + (block - 8), image.format != Format::BC1, colours);
            if (image.format == Format::BC2) {
                for (int i = 0; i < 16; ++i) alphas[i] = widen((b[i / 2] >> (4 * (i & 1))) & 15, 4);
            } else if (image.format == Format::BC3) {
                bc3_alphas(b, alphas);
            } else {
                for (int i = 0; i < 16; ++i) alphas[i] = colours[i][3];
            }
            for (int i = 0; i < 16; ++i) {
                uint8_t* p = &out[((static_cast<size_t>(by) * 4 + i / 4) * w + bx * 4 + i % 4) * 4];
                memcpy(p, colours[i], 3);
                p[3] = alphas[i];
            }
        }
    }
    image.data = std::move(out);
    image.levels.clear();
    image.format = Format::BGRA8;
    image.pitch = static_cast<uint32_t>(w) * 4;
    return true;
}

void add_levels(Image& image) {
    image.levels.clear();
    if (image.format != Format::BGRA8 || image.width <= 0 || image.height <= 0) return;
    size_t pitch = image.pitch ? image.pitch : static_cast<size_t>(image.width) * 4;
    if (image.data.size() < pitch * static_cast<size_t>(image.height - 1) + static_cast<size_t>(image.width) * 4) return;
    const uint8_t* from = image.data.data();
    for (int w = image.width, h = image.height; w > 1 || h > 1;) {
        const size_t right = w > 1 ? 4 : 0, below = h > 1 ? pitch : 0;
        const int half_w = std::max(1, w / 2), half_h = std::max(1, h / 2);
        std::vector<uint8_t> level(static_cast<size_t>(half_w) * static_cast<size_t>(half_h) * 4);
        uint8_t* to = level.data();
        for (int y = 0; y < half_h; ++y) {
            const uint8_t* at = from + static_cast<size_t>(y) * 2 * pitch;
            for (int x = 0; x < half_w; ++x, at += 8, to += 4) {
                const uint32_t p[4] = {get<uint32_t>(at), get<uint32_t>(at + right), get<uint32_t>(at + below), get<uint32_t>(at + below + right)};
                uint32_t v = 0;
                if ((((p[0] ^ p[1]) | (p[0] ^ p[2]) | (p[0] ^ p[3])) & 0xFF000000) == 0) {  // two channels at a time
                    uint32_t even = 0x00020002, odd = 0x00020002;
                    for (const uint32_t c : p) even += c & 0x00FF00FF, odd += c >> 8 & 0x00FF00FF;
                    v = (even >> 2 & 0x00FF00FF) | (odd >> 2 & 0x00FF00FF) << 8;
                } else {
                    uint32_t solid = 0;
                    for (const uint32_t c : p) solid += c >> 24;
                    for (int shift = 0; shift < 24; shift += 8) {
                        uint32_t sum = solid / 2;
                        for (const uint32_t c : p) sum += (c >> shift & 0xFF) * (c >> 24);
                        v |= sum / solid << shift;
                    }
                    v |= (solid + 2) / 4 << 24;
                }
                memcpy(to, &v, 4);
            }
        }
        image.levels.push_back(std::move(level));
        from = image.levels.back().data();
        w = half_w;
        h = half_h;
        pitch = static_cast<size_t>(w) * 4;
    }
}

void shrink_to(Image& image, int side) {
    if (image.format != Format::BGRA8) return;
    while ((image.width > side || image.height > side) && image.width >= 2 && image.height >= 2) {
        const int w = image.width / 2, h = image.height / 2;
        std::vector<uint8_t> out(static_cast<size_t>(w) * h * 4);
        for (int y = 0; y < h; ++y) {
            const uint8_t* r0 = image.data.data() + static_cast<size_t>(2 * y) * image.pitch;
            const uint8_t* r1 = r0 + image.pitch;
            for (int x = 0; x < w; ++x) {
                for (int i = 0; i < 4; ++i) {
                    const int sum = r0[8 * x + i] + r0[8 * x + 4 + i] + r1[8 * x + i] + r1[8 * x + 4 + i];
                    out[(static_cast<size_t>(y) * w + x) * 4 + i] = static_cast<uint8_t>((sum + 2) / 4);
                }
            }
        }
        image.data = std::move(out);
        image.width = w;
        image.height = h;
        image.pitch = static_cast<uint32_t>(w) * 4;
    }
}

}  // namespace sampde::txd
