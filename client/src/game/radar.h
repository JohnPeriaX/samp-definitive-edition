#pragma once

#include <cstdint>
#include <vector>

#include "game/ped.h"
#include "net/bitstream.h"
#include "net/samp.h"

// What SA-MP puts on the radar and the map: the markers of the players in their colours, the server's map icons,
// its checkpoint and race checkpoint. Messages come on the game thread; the game's blips are made in run(), while
// the scripts run.
namespace sampde::radar {

void configure(const net::ServerInfo& server);       // at the join: which players get markers
bool on_rpc(uint8_t id, const net::BitStream& data);  // true: one of its RPCs
void on_markers(const net::BitStream& data);          // ID_MARKERS_SYNC: where the players far away are

struct Player {
    int id = 0;
    uint32_t colour = 0;  // 0xRRGGBBAA: no marker when the alpha is 0
    int32_t handle = -1;  // its ped here, -1 = not streamed in
};
void run(const std::vector<Player>& players, int32_t me, const ped::Vec3& me_at);  // me: our ped's handle, -1 = none

bool goal(ped::Vec3& at);  // where the server's checkpoint is (else its race checkpoint), if it is marked: true
int32_t goal_blip();       // ... and the blip there, -1 = none

void reset();  // the session is over: everything goes off the radar in the next run()

}  // namespace sampde::radar
