#pragma once

// How fast everything falls (SetGravity, SetPlayerGravity). Game thread only.
namespace sampde::gravity {

inline constexpr float kGames = 0.008f;  // metres per tick (1/50 s) and tick

void set(float per_tick);

}  // namespace sampde::gravity
