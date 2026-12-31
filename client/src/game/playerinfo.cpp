#include "game/playerinfo.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "debuglog.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"

namespace sampde::playerinfo {
namespace {

using mem::at;
using mem::field;

constexpr float kFull = 100.0f, kMost = 176.0f;           // San Andreas: at the start, and with the statistic at its end
constexpr float kLengthOfFull = 2000.0f / 3, kLongest = 1000.0f;
constexpr float kPerPoint = 0.22f;                        // what this game makes of the statistic; the original 0.176

using DrawFn = void(__fastcall*)(uintptr_t widget, uintptr_t ped, uintptr_t player);
DrawFn o_draw = nullptr;

float& statistic() { return at<float>(off::kStatMaxHealth); }

// The frame is a picture of its own beside that of the weapon. None of the game's scripts ever touches it.
void take_frame_off(uintptr_t widget) {
    static ue::Ref done;
    const uintptr_t item = ue::pointed_at(widget + off::kWidgetItem);
    if (!item || ue::same(done, item)) return;
    done = ue::ref_to(item);
    const uint32_t where = ue::property(item, "BorderImage");
    const uintptr_t frame = where ? field<uintptr_t>(item, where) : 0;
    uint8_t hidden = 2;  // ESlateVisibility
    const bool off = frame && ue::call(frame, "SetVisibility", &hidden, sizeof(hidden));
    DLOG("playerinfo: the frame round the weapon %s", off ? "is taken off" : "was not found");
}

// The game takes the length from the statistic and what fills it from the player: both only for the picture.
void __fastcall hk_draw(uintptr_t widget, uintptr_t ped, uintptr_t player) {
    take_frame_off(widget);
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
    for (const off::CodePatch& p : off::kWeaponArrows)
        hooks::patch("the arrows beside the weapon", &at<uint8_t>(p.rva), p.signature, p.bytes, p.size);
    return hooks::attach("CWidgetPlayerInfo: the bars", &at<uint8_t>(off::kFnDrawBars), off::kSigDrawBars, reinterpret_cast<void*>(&hk_draw),
                         reinterpret_cast<void**>(&o_draw));
}

void update() { statistic() = (kFull + 0.14f) / kPerPoint; }  // 0.14: the original's 569 points

}  // namespace sampde::playerinfo
