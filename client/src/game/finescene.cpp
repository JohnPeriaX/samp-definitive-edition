#include "game/finescene.h"

#include <algorithm>
#include <cmath>

#include "debuglog.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "ui/overlay.h"

namespace sampde::finescene {
namespace {

constexpr float kFinest = 200, kWorthIt = 1.2f;
constexpr float kMostLines = 2160;    // of a scene: beyond that a frame takes too long
constexpr float kBytes = 160;         // of the card for a point of the scene, all its pictures together
constexpr int kLeftOver = 512;        // megabytes nobody touches

float g_before = 0, g_ours = 0;

}  // namespace

float scale_for(float now, int width, int height, int free) {
    if (now <= 0 || width <= 0 || height <= 0) return now;
    const float points = static_cast<float>(width) * static_cast<float>(height) / 1e4f;  // at one percent
    const float room = static_cast<float>(free - kLeftOver) * 1048576 / kBytes;
    if (room <= 0) return now;
    // The engine keeps the pictures of the old size for a while: the new ones need all of their room.
    const float finest = std::min({kFinest, 100 * kMostLines / static_cast<float>(height), std::sqrt(room / points)});
    return finest >= now * kWorthIt ? finest : now;
}

bool set(bool on, int width, int height) {
    float* const scale = mem::at<float*>(off::kSceneScaleRef);
    if (!scale) return false;
    if (!on) {
        if (scale[0] == g_ours) scale[0] = scale[1] = g_before;  // or the settings have changed it meanwhile
        return false;
    }
    const overlay::VideoMemory card = overlay::video_memory();
    const float finer = scale_for(scale[0], width, height, card.budget - card.used);
    DLOG("a picture: the scene at %.0f %% instead of %.0f, %d of %d MB of the card are used", finer, scale[0], card.used, card.budget);
    if (finer <= scale[0]) return false;
    g_before = scale[0];
    scale[0] = scale[1] = g_ours = finer;
    return true;
}

}  // namespace sampde::finescene
