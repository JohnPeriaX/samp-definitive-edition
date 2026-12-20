#pragma once

#include "net/samp.h"

// The doors of the game's own maps with their yellow markers: CJ's house, the shops and the like. Like SA-MP, a
// server that calls DisableInteriorEnterExits gets none of them. Game thread only.
namespace sampde::entrances {

void configure(const net::ServerInfo& server);
void update();  // every frame while the scripts run
void reset();   // the session is over: the game gets them back

}  // namespace sampde::entrances
