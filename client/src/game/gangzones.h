#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "net/bitstream.h"

// SA-MP's gang zones (GangZoneShowForPlayer, GangZoneFlashForPlayer): coloured fields on the radar and on the map of
// the menu, drawn by this game's own overlay of the gangs' territories. Game thread only.
namespace sampde::gangzones {

bool install();                                       // false: a part of it does not fit this version of the game
bool on_rpc(uint8_t id, const net::BitStream& data);  // true: one of its RPCs
void reset();                                         // the session is over: all of them go

// ---- the rules, which touch nothing of the game

namespace detail {
inline float light(float screen) { return screen <= 0.04045f ? screen / 12.92f : std::pow((screen + 0.055f) / 1.055f, 2.4f); }
}  // namespace detail

// A zone's colour as the radar's mesh wants it, for the look it has in SA-MP. SA lays a zone over its map in the
// screen's own values: alpha * colour + (1 - alpha) * map. This game mixes light and turns the sum into the screen's
// values afterwards, so with SA's colour and alpha what lies under a zone comes out 20 to 25 of 255 too bright, black
// ones the most. Here the colour and the alpha that come nearest to SA's picture over the colours this game's map is
// made of. abgr: 0xAABBGGRR, as SA-MP sends it; out: 0xAARRGGBB, an FColor whose colour is light.
inline uint32_t paint(uint32_t abgr) {
    static constexpr uint32_t kMap[] = {0x000000, 0x234F3B, 0x588150, 0x8C7A52, 0x695C3A, 0x564A31,
                                        0x4A3E24, 0x79C2F3, 0x979797, 0x737373, 0x565656, 0xC2C2C2};
    constexpr int kCount = static_cast<int>(sizeof(kMap) / sizeof(kMap[0]));
    const float alpha = static_cast<float>(abgr >> 24) / 255.0f;
    if (abgr >> 24 == 0) return 0;
    float map[3][kCount], want[3][kCount], weight[3][kCount], sum[3] = {};
    for (int c = 0; c < 3; ++c) {
        const float own = static_cast<float>(abgr >> (8 * c) & 0xFF) / 255.0f;  // red, green, blue
        for (int i = 0; i < kCount; ++i) {
            const float under = static_cast<float>(kMap[i] >> (16 - 8 * c) & 0xFF) / 255.0f;
            map[c][i] = detail::light(under);
            want[c][i] = detail::light(alpha * own + (1.0f - alpha) * under);
            const float seen = std::pow(std::max(want[c][i], 0.004f), -7.0f / 12.0f);  // how much a bit of light shows
            weight[c][i] = seen * seen;
            sum[c] += weight[c][i];
        }
    }
    float best = 0.0f, best_light[3] = {}, best_error = -1.0f;
    for (int step = 1; step <= 255; ++step) {
        const float a = static_cast<float>(step) / 255.0f;
        float light[3], error = 0.0f;
        for (int c = 0; c < 3; ++c) {
            float mean = 0.0f;
            for (int i = 0; i < kCount; ++i) mean += weight[c][i] * (want[c][i] - (1.0f - a) * map[c][i]);
            light[c] = std::clamp(mean / sum[c], 0.0f, a);
            for (int i = 0; i < kCount; ++i) {
                const float off = light[c] + (1.0f - a) * map[c][i] - want[c][i];
                error += weight[c][i] * off * off;
            }
        }
        if (best_error >= 0.0f && error >= best_error) continue;
        best = a, best_error = error;
        for (int c = 0; c < 3; ++c) best_light[c] = light[c];
    }
    const auto byte = [](float v) { return static_cast<uint32_t>(std::lround(std::clamp(v, 0.0f, 1.0f) * 255.0f)); };
    return byte(best) << 24 | byte(best_light[0] / best) << 16 | byte(best_light[1] / best) << 8 | byte(best_light[2] / best);
}

// An area as this game's overlay (0x11c5190) hands it to the radar's actor: two corners in Unreal's centimetres and its
// colour; the gang's is only asked for in the colour-blind mode.
struct Area {
    float x1 = 0, y1 = 0, z1 = 0, x2 = 0, y2 = 0, z2 = 0;
    uint32_t colour = 0, gang = 0;
};
static_assert(sizeof(Area) == 0x20);

// samp.dll's pool (0.3.7-R1, 0x2170 to 0x2260).
class Zones {
  public:
    static constexpr int kMost = 1024;  // of its pool: beyond it samp.dll writes over something else
    static constexpr uint64_t kBeatMs = 500;

    // One of that id that is there already goes, with its flashing.
    void show(int id, float min_x, float min_y, float max_x, float max_y, uint32_t abgr) {
        if (id < 0 || id >= kMost) return;
        hide(id);
        for (const float v : {min_x, min_y, max_x, max_y})
            if (!std::isfinite(v)) return;
        if (zones_.empty()) zones_.resize(kMost);
        Zone& z = zones_[static_cast<size_t>(id)];
        z.shown = true;
        z.area = {side(min_x), -side(min_y), 0, side(max_x), -side(max_y), 0, 0, 0};
        z.own = z.other = painted(abgr);
        ++count_;
    }
    void flash(int id, uint32_t abgr) {
        if (known(id)) zones_[static_cast<size_t>(id)].other = painted(abgr);
    }
    void stop(int id) {
        if (known(id)) zones_[static_cast<size_t>(id)].other = zones_[static_cast<size_t>(id)].own;
    }
    void hide(int id) {
        if (!known(id)) return;
        zones_[static_cast<size_t>(id)] = {};
        --count_;
    }
    void clear() {
        zones_.clear();
        count_ = 0;
    }
    int count() const { return count_; }

    // One beat for all of them, on which every flashing one shows its other colour: asked each time they are drawn.
    bool beat(uint64_t now_ms) {
        if (now_ms - last_ >= kBeatMs) {
            second_ = !second_;
            last_ = now_ms;
        }
        return second_;
    }

    // fn(area) for each one that can be seen, the lowest id first: a later one lies over it.
    template <typename Fn>
    void each(bool second, Fn&& fn) const {
        for (const Zone& z : zones_) {
            const uint32_t colour = second ? z.other : z.own;
            if (!z.shown || colour >> 24 == 0) continue;
            Area area = z.area;
            area.colour = colour;
            fn(area);
        }
    }

  private:
    struct Zone {
        Area area;
        uint32_t own = 0, other = 0;
        bool shown = false;
    };
    bool known(int id) const { return id >= 0 && static_cast<size_t>(id) < zones_.size() && zones_[static_cast<size_t>(id)].shown; }
    uint32_t painted(uint32_t abgr) {  // a server has a few colours for all of its zones
        if (paints_.size() > 256) paints_.clear();
        const auto [at, fresh] = paints_.try_emplace(abgr, 0u);
        if (fresh) at->second = paint(abgr);
        return at->second;
    }
    // Servers darken everything with a zone far larger than the map; the mesh need not be larger than one can see.
    static float side(float metres) { return std::clamp(metres, -20000.0f, 20000.0f) * 100.0f; }

    std::vector<Zone> zones_;
    std::unordered_map<uint32_t, uint32_t> paints_;
    int count_ = 0;
    bool second_ = false;
    uint64_t last_ = 0;
};

}  // namespace sampde::gangzones
