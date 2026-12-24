#include "game/gravity.h"

#include <windows.h>

#include <cmath>

#include "game/follow.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "log.h"

namespace sampde::gravity {
namespace {

struct Constant {
    uintptr_t at;
    float part;
};
constexpr Constant kAll[] = {{off::kGravity, 1.0f},          {off::kGravityOfJump, 0.35f}, {off::kGravityOfThrust, 0.3f},
                             {off::kGravityOfWater, 0.4f},   {off::kGravityOfFlight, 0.9f}};

bool write(float& to, float value) {
    DWORD before = 0;
    if (!VirtualProtect(&to, sizeof(to), PAGE_READWRITE, &before)) return false;
    to = value;
    VirtualProtect(&to, sizeof(to), before, &before);
    return true;
}

}  // namespace

// SA-MP writes over the constant itself (samp.dll 0.3.7-R1 0x9c9a0), which the whole of SA reads: people, vehicles,
// what is thrown and what swings. This game has one of its own for the same places.
void set(float per_tick) {
    static float last = kGames;
    if (!std::isfinite(per_tick) || per_tick == last) return;
    for (const Constant& c : kAll) {
        const float there = mem::at<float>(c.at);
        if (std::fabs(there - last * c.part) > 1e-6f + std::fabs(last) * 1e-5f) {
            SLOG("gravity: %g cannot be set, %g is in the place of %g", per_tick, there, last * c.part);
            return;
        }
    }
    for (const Constant& c : kAll) write(mem::at<float>(c.at), per_tick * c.part);
    last = per_tick;
    follow::set_gravity(per_tick);
    SLOG("gravity: %g", per_tick);
}

}  // namespace sampde::gravity
