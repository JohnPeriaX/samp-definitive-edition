#pragma once

#include <cstdint>
#include <vector>

#include "game/remote.h"
#include "net/samp.h"

// The bullets of players, as SA-MP makes up for lag: the shooter's game decides what a bullet hits and tells it
// (packet 206), the others show that very shot, with its sound (gunvoice.h). A gun another player fires by its keys
// takes the next bullet from the clip; where it flies only its owner's game knows. Game thread only.
namespace sampde::shots {

bool install();                      // after footing
void configure(uint32_t lag_comp);   // at the join: the server's lagcompmode
void reset();                        // the session is over

void take(std::vector<net::BulletSync>& out);  // what our player has fired since the last call

// Another player's shot has come. When to replay it, in milliseconds of net::now_us().
double came(remote::Player* by, const net::BulletSync& shot, uint64_t received_us);
// Among the scripts, for every other player: a shot of its gun whose bullet has not come is heard after all.
void listen(remote::Player* player);
// Among the scripts: another player's shot. `target` is what it has hit, as far as that is here (0: it is not, or it was
// nothing of the server's). False: there was nobody to fire it.
bool replay(remote::Player* by, const net::BulletSync& shot, uintptr_t target);

}  // namespace sampde::shots
