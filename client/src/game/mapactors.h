#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "game/ped.h"

// The map as this game draws it: an Unreal actor per entity of the map (IPLMapActor SM_<model>, BP_<model>_C and
// others) where the original map has it or with its place in the mesh, a mesh component of a bigger actor, or a copy of
// an instanced mesh; and what only this game has on its buildings (lamps, flowers, cameras). The game's own entities do
// not draw, so a removed building is hidden here too. Game thread only.
namespace sampde::mapactors {

struct Removal {
    std::string name;  // the model's name in lower case; empty: any model
    ped::Vec3 at;
    float radius = 0;
    int model = -1;
};

bool install();  // what is hidden here the game cannot show again
bool kept_hidden(uintptr_t actor);
// An actor of the server's that is not ready to be seen: hidden, whatever the game wants, until it is told otherwise.
void keep_unseen(uintptr_t actor, bool unseen);

void add(const Removal& removal);  // removals are only added; every actor is judged again

// SA's models by name (lower case): an actor that goes by none of them is something only this game has.
void know_model(const std::string& name, int model);
// The game's own entity of that model nearest to p, within `flat` metres sideways and `up` metres up or down:
// 1 it is removed, 0 it stands, -1 there is none.
using Nearest = int (*)(int model, const float p[3], float flat, float up);
void set_nearest(Nearest nearest);

struct Result {
    bool ran = false;     // false: the look goes on, or Unreal's objects are not there (yet), or reading them failed once
    int hidden = 0;       // actors hidden now
    int new_ones = 0;     // of them, not hidden before this look
    int shown_again = 0;  // hidden before, now out of every removal (moved, or the server's own now)
    int pieces = 0, new_pieces = 0, pieces_back = 0;  // the same for pieces (mesh components) of bigger actors
    int extras = 0, new_extras = 0, extras_back = 0;  // ... for what only this game has on what is hidden
    int copies = 0, new_copies = 0;  // copies of instanced meshes (one component, many places): hidden by scale 0
};

// A look over Unreal's objects: those new since the last look are sorted out, actors are judged when new, moved or
// after add(), and those the removals cover are hidden (again: the game may show them). Not `whole`: a slice of it a
// call, the result with the last one.
Result scan(bool whole = true);

int covers(size_t removal);  // actors that removal hides now

// For the log: the actors around a removal that has hidden nothing, with the names they go by.
void describe_near(size_t removal, float range);

}  // namespace sampde::mapactors
