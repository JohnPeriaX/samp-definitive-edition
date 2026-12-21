#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "game/ped.h"

// The map as this game draws it: an Unreal actor per entity of the map (IPLMapActor SM_<model>, BP_<model>_C and
// others) where the original map has it, a mesh component of a bigger actor, or a copy of an instanced mesh. The game's own entities do not draw, so a removed building is hidden here
// too. Game thread only.
namespace sampde::mapactors {

struct Removal {
    std::string name;  // the model's name in lower case; empty: any model
    ped::Vec3 at;
    float radius = 0;
};

void add(const Removal& removal);  // removals are only added; every actor is judged again

struct Result {
    bool ran = false;     // false: Unreal's objects are not there (yet), or reading them failed once
    int hidden = 0;       // actors hidden now
    int new_ones = 0;     // of them, not hidden before this call
    int shown_again = 0;  // hidden before, now out of every removal (moved, or the server's own now)
    int pieces = 0, new_pieces = 0, pieces_back = 0;  // the same for pieces (mesh components) of bigger actors
    int copies = 0, new_copies = 0;  // copies of instanced meshes (one component, many places): hidden by scale 0
};

// One look over Unreal's objects: those new since the last look are sorted out, actors are judged when new, moved
// or after add(), and those the removals cover are hidden (again: the game may show them).
Result scan();

int covers(size_t removal);  // actors that removal hides now

// For the log: the actors around a removal that has hidden nothing, with the names they go by.
void describe_near(size_t removal, float range);

}  // namespace sampde::mapactors
