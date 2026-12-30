#include "game/healthbar.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::healthbar {
namespace {

using mem::at;
using mem::field;

constexpr float kFull = 100.0f, kMost = 176.0f;           // San Andreas: at the start, and with the statistic at its end
constexpr float kLengthOfFull = 2000.0f / 3, kLongest = 1000.0f;
constexpr float kPerPoint = 0.22f;                        // what this game makes of the statistic; the original 0.176

using DrawFn = void(__fastcall*)(uintptr_t widget, uintptr_t ped, uintptr_t player);
DrawFn o_draw = nullptr;

float& statistic() { return at<float>(off::kStatMaxHealth); }

// The game takes the length from the statistic and what fills it from the player: both only for the picture.
void __fastcall hk_draw(uintptr_t widget, uintptr_t ped, uintptr_t player) {
    if (!ped || !player) return o_draw(widget, ped, player);
    const Bar bar = bar_of(field<float>(ped, off::kPedHealth));
    uint8_t& full = field<uint8_t>(player, off::kPlayerInfoMaxHealth);
    const float points = std::exchange(statistic(), bar.length);
    const uint8_t most = std::exchange(full, bar.full);
    o_draw(widget, ped, player);
    statistic() = points;
    full = most;
}

}  // namespace

Bar bar_of(float health) {
    if (!(health > kFull)) return {static_cast<uint8_t>(kFull), kLengthOfFull};
    const float more = std::min((health - kFull) / (kMost - kFull), 1.0f);
    return {static_cast<uint8_t>(std::ceil(std::min(health, 255.0f))), kLengthOfFull + more * (kLongest - kLengthOfFull)};
}

bool install() {
    return hooks::attach("CWidgetPlayerInfo: the bars", &at<uint8_t>(off::kFnDrawBars), off::kSigDrawBars, reinterpret_cast<void*>(&hk_draw),
                         reinterpret_cast<void**>(&o_draw));
}

void update() { statistic() = (kFull + 0.14f) / kPerPoint; }  // 0.14: the original's 569 points

}  // namespace sampde::healthbar
