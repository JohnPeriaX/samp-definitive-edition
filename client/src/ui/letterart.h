#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// The picture of the edge round a letter of a text draw.
namespace sampde::letters {

struct Cover {  // how much of each pixel is covered, rows from the top
    int width = 0, height = 0;
    std::vector<uint8_t> data;
};

// A letter drawn `fine` times as large, with an edge of rx and ry (pixels of the screen) round it and the letter itself
// filled in, in the size of the screen. SA draws an edge as eight more letters that far away on each side, which leaves
// holes and double rims where a letter is thinner than its edge is wide; this is what they are to look like. `big` has
// to be free of the letter as far as the edge reaches, and its sizes are multiples of `fine`.
inline Cover edged(const Cover& big, int fine, float rx, float ry) {
    const int w = big.width, h = big.height;
    const float ax = std::max(rx * static_cast<float>(fine), 0.01f), ay = std::max(ry * static_cast<float>(fine), 0.01f);
    constexpr float kFar = 1e6f;
    // How far the letter is, in edges: down its column first, then over the columns.
    std::vector<float> down(static_cast<size_t>(w) * static_cast<size_t>(h), kFar), all(down.size(), kFar);
    const auto row = [w](std::vector<float>& v, int y) { return v.data() + static_cast<size_t>(y) * static_cast<size_t>(w); };
    for (int y = 0; y < h; ++y) {
        const uint8_t* in = big.data.data() + static_cast<size_t>(y) * static_cast<size_t>(w);
        float* out = row(down, y);
        const float* above = y ? row(down, y - 1) : nullptr;
        for (int x = 0; x < w; ++x) out[x] = in[x] >= 128 ? 0.0f : above ? above[x] + 1 : kFar;
    }
    for (int y = h - 2; y >= 0; --y) {
        float* out = row(down, y);
        const float* below = row(down, y + 1);
        for (int x = 0; x < w; ++x) out[x] = std::min(out[x], below[x] + 1);
    }
    for (float& v : down) v = std::min(v / ay * (v / ay), kFar);
    const int reach = static_cast<int>(std::ceil(ax)) + 1;
    for (int dx = -reach; dx <= reach; ++dx) {
        const float more = static_cast<float>(dx) / ax * (static_cast<float>(dx) / ax);
        const int from = std::max(0, -dx), to = std::min(w, w - dx);
        for (int y = 0; y < h; ++y) {
            const float* in = row(down, y) + dx;
            float* out = row(all, y);
            for (int x = from; x < to; ++x) out[x] = std::min(out[x], in[x] + more);
        }
    }
    Cover small;
    small.width = w / fine;
    small.height = h / fine;
    small.data.resize(static_cast<size_t>(small.width) * static_cast<size_t>(small.height));
    const float radius = std::max(ax, ay), part = 255.0f / static_cast<float>(fine * fine);
    for (int y = 0; y < small.height; ++y) {
        for (int x = 0; x < small.width; ++x) {
            float sum = 0;
            for (int j = 0; j < fine; ++j) {
                const float* in = row(all, y * fine + j) + x * fine;
                // A pixel is half a pixel wide to both sides of its middle, and so is the letter's last one.
                for (int i = 0; i < fine; ++i) sum += std::clamp((1 - std::sqrt(in[i])) * radius + 1, 0.0f, 1.0f);
            }
            small.data[static_cast<size_t>(y) * static_cast<size_t>(small.width) + static_cast<size_t>(x)] =
                static_cast<uint8_t>(sum * part + 0.5f);
        }
    }
    return small;
}

// The colour's strength for an edge of one picture: along a straight side SA lays three of its eight letters over each
// other.
inline uint32_t edge_alpha(uint32_t alpha) {
    const float through = 1 - static_cast<float>(alpha) / 255.0f;
    return static_cast<uint32_t>((1 - through * through * through) * 255.0f + 0.5f);
}

}  // namespace sampde::letters
