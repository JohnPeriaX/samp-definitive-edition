#pragma once

#include <cstdint>
#include <vector>

#include "game/remote.h"
#include "net/samp.h"

// The bullets of players, as SA-MP makes up for lag: the shooter's game decides what a bullet hits and tells it
// (packet 206), the others show that very shot. A gun another player fires by its keys gives the sound and the next
// bullet of the clip; where the bullet flies only its owner's game knows. Game thread only.
namespace sampde::shots {

bool install();                      // after footing
void configure(uint32_t lag_comp);   // at the join: the server's lagcompmode
void reset();                        // the session is over

void take(std::vector<net::BulletSync>& out);  // what our player has fired since the last call

// Among the scripts: another player's shot. `target` is what it has hit, as far as that is here (0: it is not, or it was
// nothing of the server's). False: there was nobody to fire it.
bool replay(remote::Player* by, const net::BulletSync& shot, uintptr_t target);

}  // namespace sampde::shots
