#pragma once

#include <cstdint>

#include "game/ped.h"

// The players look where their cameras look, on foot and in vehicles, as SA-MP has it (samp.dll 0.3.7 0x2f80 for our own
// player, 0x10ea0 for the others): five times a second the head is told of a point 20 m along the camera's way.
// /headmove turns that off. Game thread only.
namespace sampde::heads {

constexpr int kOwnMs = 2000, kTheirsMs = 1000;  // how long a head stays there when nothing more comes

bool install();

// front: the camera's way. told_at: when that ped was told last, in the game's time. Drinking or smoking keeps the head.
void look(uintptr_t ped, const ped::Vec3& front, int ms, int special_action, uint32_t& told_at);

}  // namespace sampde::heads
