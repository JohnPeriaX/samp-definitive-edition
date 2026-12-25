#pragma once

#include <cstdint>

#include "game/aboard.h"
#include "game/ped.h"
#include "net/samp.h"

// Everybody who stands on something that moves goes with it, the rules are in aboard.h. Here is what they need to know of
// the game: the things, where they are in this frame, what the local player stands on. All of them are put to their places
// after the game has moved everything, as samp.dll does it: before that nobody knows where the things will be.
// Game thread only.
namespace sampde::surfing {

bool install();

// Where another player stands, by a packet of theirs. heading: where it looks, radians; due: when it should have come,
// ticks; share: 0..1, another one for every player. says: one of their packets has told it, then those that do not mean
// that it is on nothing somebody drives.
void packet(aboard::Stand& s, bool& says, const net::FootSync& f, float heading, double due, float share);

// The thing it stands on takes it along now.
bool carries(const aboard::Stand& s);
// Its place there, once per frame after the game has moved the thing. here: where its ped is.
aboard::Place place(aboard::Stand& s, const ped::Vec3& here);
ped::Vec3 speed_at(const aboard::Stand& s, const ped::Vec3& here);  // of the thing, per tick

// The local player: what it stands on that takes it along, as in net::Surf; 0 = nothing.
int on();
uintptr_t thing();      // that CEntity*, 0 = none
net::Surf told();       // for our own packet
void let_go();          // the server has put the player somewhere else

}  // namespace sampde::surfing
