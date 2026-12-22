#pragma once

#include <cstdint>
#include <vector>

// How the players walk: in SA-MP every skin walks the way its ped does in the game (peds.ide), CJ's walk is only
// for a server that asks for it (UsePlayerPedAnims). The game gives every player ped CJ's walk. Game thread only,
// while the scripts run.
namespace sampde::walkstyle {

void configure(bool cj_walk);  // at the join
void respawned();              // the local player spawned: its walk is set again a moment later

// The player peds of this frame: the local one and those of the other players. Sets a walk where the skin changed.
void update(const std::vector<uintptr_t>& peds);

void reset();  // the session is over

bool woman(uintptr_t ped);  // by the way its model walks

}  // namespace sampde::walkstyle
