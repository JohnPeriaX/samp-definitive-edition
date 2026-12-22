#pragma once

#include <cstdint>

#include "net/bitstream.h"

// The actors of the server (SA-MP's CreateActor): peds that stand where the server puts them and play what it tells
// them, made like samp.dll's CActorPed (0x10097c60): a ped of type 5, its feet a metre below the given point, no
// critical hits, a decision maker that ignores everything around (65542); invulnerable: proof against all, else
// against collisions only. One without a floor stays at its place, see footing.h. Game thread only.
namespace sampde::actors {

bool on_rpc(uint8_t id, const net::BitStream& data);  // true: one of its RPCs
void update(bool in_world);                           // every frame while the scripts run
void reset();                                         // the session is over: they go in the next update
int id_of(uintptr_t ped);                             // -1: it is none of them

}  // namespace sampde::actors
