#include "ui/bc.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <utility>

namespace sampde::bc {
namespace {

using Colour = std::array<float, 3>;  // as the picture's bytes: blue, green, red

struct Block {
    Colour colour[16];
    float weight[16];  // what cannot be seen counts for nothing
    uint8_t alpha[16];
};

float dot(const Colour& a, const Colour& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

uint16_t to_565(const Colour& c) {
    const auto part = [](float v, int most) { return static_cast<uint16_t>(std::clamp(static_cast<int>(v * static_cast<float>(most) / 255 + 0.5f), 0, most)); };
    return static_cast<uint16_t>(part(c[2], 31) << 11 | part(c[1], 63) << 5 | part(c[0], 31));
}

Colour from_565(uint16_t v) {
    const int r = v >> 11, g = v >> 5 & 63, b = v & 31;
    return {static_cast<float>(b << 3 | b >> 2), static_cast<float>(g << 2 | g >> 4), static_cast<float>(r << 3 | r >> 2)};
}

constexpr float kOfFirst[4] = {1, 0, 2.0f / 3, 1.0f / 3};  // what each index takes of the first colour

struct Fit {
    uint16_t first = 0, second = 0;
    uint8_t index[16] = {};
    float error = 0;
};

Fit fit(const Block& b, const Colour& one, const Colour& other) {
    Fit f;
    f.first = to_565(one), f.second = to_565(other);
    if (f.first < f.second) std::swap(f.first, f.second);  // so that there are four colours and no hole
    const Colour a = from_565(f.first), z = from_565(f.second);
    Colour shades[4];
    for (int k = 0; k < 4; ++k)
        for (int c = 0; c < 3; ++c) shades[k][c] = a[c] * kOfFirst[k] + z[c] * (1 - kOfFirst[k]);
    const int count = f.first == f.second ? 1 : 4;
    for (int i = 0; i < 16; ++i) {
        float least = 1e30f;
        for (int k = 0; k < count; ++k) {
            const Colour off{b.colour[i][0] - shades[k][0], b.colour[i][1] - shades[k][1], b.colour[i][2] - shades[k][2]};
            const float d = dot(off, off);
            if (d < least) least = d, f.index[i] = static_cast<uint8_t>(k);
        }
        f.error += least * b.weight[i];
    }
    return f;
}

void put_colours(const Block& b, uint8_t* out) {
    Colour mean{};
    float all = 0;
    for (int i = 0; i < 16; ++i) {
        for (int c = 0; c < 3; ++c) mean[c] += b.colour[i][c] * b.weight[i];
        all += b.weight[i];
    }
    for (float& m : mean) m /= all;
    // along the way in which they differ most
    float spread[3][3] = {};
    for (int i = 0; i < 16; ++i)
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c) spread[r][c] += (b.colour[i][r] - mean[r]) * (b.colour[i][c] - mean[c]) * b.weight[i];
    Colour way{0.577f, 0.577f, 0.577f};
    for (int k = 0; k < 6; ++k) {
        Colour next{};
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 3; ++c) next[r] += spread[r][c] * way[c];
        const float length = std::sqrt(dot(next, next));
        if (length < 1e-4f) break;
        for (int c = 0; c < 3; ++c) way[c] = next[c] / length;
    }
    float low = 0, high = 0;
    for (int i = 0; i < 16; ++i) {
        if (b.weight[i] < 0.01f) continue;
        const float t = dot({b.colour[i][0] - mean[0], b.colour[i][1] - mean[1], b.colour[i][2] - mean[2]}, way);
        low = std::min(low, t), high = std::max(high, t);
    }
    const float in = (high - low) / 16;
    const auto along = [&](float t) { return Colour{mean[0] + way[0] * t, mean[1] + way[1] * t, mean[2] + way[2] * t}; };
    Fit best = fit(b, along(high - in), along(low + in));
    for (int k = 0; k < 2 && best.error > 0; ++k) {  // the two ends that suit the chosen shades best
        float aa = 0, bb = 0, ab = 0;
        Colour ax{}, bx{};
        for (int i = 0; i < 16; ++i) {
            const float p = kOfFirst[best.index[i]], q = 1 - p, w = b.weight[i];
            aa += p * p * w, bb += q * q * w, ab += p * q * w;
            for (int c = 0; c < 3; ++c) ax[c] += p * w * b.colour[i][c], bx[c] += q * w * b.colour[i][c];
        }
        const float whole = aa * bb - ab * ab;
        if (whole < 1e-3f) break;
        Colour one, other;
        for (int c = 0; c < 3; ++c) one[c] = (ax[c] * bb - bx[c] * ab) / whole, other[c] = (bx[c] * aa - ax[c] * ab) / whole;
        const Fit next = fit(b, one, other);
        if (next.error >= best.error) break;
        best = next;
    }
    uint32_t bits = 0;
    for (int i = 0; i < 16; ++i) bits |= static_cast<uint32_t>(best.index[i]) << (2 * i);
    std::memcpy(out, &best.first, 2);
    std::memcpy(out + 2, &best.second, 2);
    std::memcpy(out + 4, &bits, 4);
}

void put_alpha(const Block& b, uint8_t* out) {
    const auto [low, high] = std::minmax_element(b.alpha, b.alpha + 16);
    const int a = *high, z = *low;
    int shades[8] = {a, z};
    for (int k = 1; k < 7; ++k) shades[k + 1] = (a * (7 - k) + z * k + 3) / 7;
    uint64_t bits = 0;
    for (int i = 0; i < 16 && a != z; ++i) {
        int best = 0;
        for (int k = 1; k < 8; ++k)
            if (std::abs(shades[k] - b.alpha[i]) < std::abs(shades[best] - b.alpha[i])) best = k;
        bits |= static_cast<uint64_t>(best) << (3 * i);
    }
    out[0] = static_cast<uint8_t>(a), out[1] = static_cast<uint8_t>(z);
    std::memcpy(out + 2, &bits, 6);
}

std::vector<uint8_t> blocks_of(const uint8_t* pixels, size_t pitch, int width, int height, bool alpha) {
    const int across = (width + 3) / 4, down = (height + 3) / 4;
    const size_t size = alpha ? 16 : 8;
    std::vector<uint8_t> out(static_cast<size_t>(across) * static_cast<size_t>(down) * size);
    uint8_t* to = out.data();
    Block b;
    for (int y = 0; y < down; ++y)
        for (int x = 0; x < across; ++x, to += size) {
            for (int i = 0; i < 16; ++i) {
                const int px = std::min(x * 4 + i % 4, width - 1), py = std::min(y * 4 + i / 4, height - 1);
                const uint8_t* p = pixels + static_cast<size_t>(py) * pitch + static_cast<size_t>(px) * 4;
                b.colour[i] = {static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])};
                b.alpha[i] = p[3];
                b.weight[i] = alpha ? static_cast<float>(p[3]) / 255 + 0.001f : 1.0f;
            }
            if (alpha) put_alpha(b, to);
            put_colours(b, to + (alpha ? 8 : 0));
        }
    return out;
}

}  // namespace

bool pack(txd::Image& image) {
    if (image.format != txd::Format::BGRA8 || image.width <= 0 || image.height <= 0 || image.width % 4 || image.height % 4) return false;
    const size_t line = static_cast<size_t>(image.width) * 4, pitch = image.pitch ? image.pitch : line;
    if (image.data.size() < pitch * static_cast<size_t>(image.height - 1) + line) return false;
    bool alpha = false;
    for (int y = 0; y < image.height && !alpha; ++y)
        for (int x = 0; x < image.width; ++x) alpha |= image.data[static_cast<size_t>(y) * pitch + static_cast<size_t>(x) * 4 + 3] < 250;
    std::vector<std::vector<uint8_t>> levels;
    int w = image.width, h = image.height;
    for (const std::vector<uint8_t>& level : image.levels) {
        w = std::max(1, w / 2), h = std::max(1, h / 2);
        if (level.size() != static_cast<size_t>(w) * static_cast<size_t>(h) * 4) return false;
        levels.push_back(blocks_of(level.data(), static_cast<size_t>(w) * 4, w, h, alpha));
    }
    image.data = blocks_of(image.data.data(), pitch, image.width, image.height, alpha);
    image.levels = std::move(levels);
    image.format = alpha ? txd::Format::BC3 : txd::Format::BC1;
    image.pitch = static_cast<uint32_t>(image.width / 4) * (alpha ? 16u : 8u);
    image.alpha = alpha;
    return true;
}

}  // namespace sampde::bc
