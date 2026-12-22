#pragma once

#include <cstdint>
#include <vector>

#include "game/ped.h"
#include "net/bitstream.h"

// RemoveBuildingForPlayer: the buildings and objects of the map a server takes away. Like SA-MP's client, the game's
// entities are not deleted but put out of sight, into interior 1 and 2000 metres down, which takes their collision
// away, and stay so until the game ends; those the map loads later go the same way. This game draws its map with
// Unreal actors of its own, so those are hidden too. Game thread only.
namespace sampde::buildings {

void configure(bool on);  // off: the removals are not done; on by default

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours

// Puts away what the new removals and the parts of the map loaded since the last time hold. Every frame while the
// scripts run, in the world or not: servers send their removals before the spawn. `player`: where the local player
// is, for the log of what found nothing near him.
void update(const ped::Vec3* player = nullptr);
void look_now();  // the map has just put more of itself into the world: what is removed of it is never seen

// A removal of that model at that place, of which this game draws nothing by itself: what was there is a part of
// something else here, and stays.
bool removed_in_vain(int model, const ped::Vec3& at);

// Where something has been taken away, every place once: its model and the matrix it had (right, forward, up, position).
struct Gone {
    int model;
    float matrix[12];
};
const std::vector<Gone>& gone();

}  // namespace sampde::buildings
