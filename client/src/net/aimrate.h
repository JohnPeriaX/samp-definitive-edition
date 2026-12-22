#pragma once

#include <cstdint>

#include "net/samp.h"

namespace sampde::net {

// How long samp.dll waits between two looks at its player's aim, in ms (0x7280; for a passenger 0x55ae, for a spectator
// 0x644e): all the time while it aims or shoots, else about once a second. 0: with each packet of its vehicle.
inline uint64_t aim_wait(const LocalState& s, bool spectating, const ServerInfo& server) {
    constexpr uint16_t kFire = 0x4, kAim = 0x80;
    if (spectating) return uint64_t{server.foot_rate} * 2;
    if (s.vehicle >= 0 && s.seat == 0) return s.turret ? 0 : 1000;
    if (s.vehicle >= 0) return s.drive_by ? 100 : 1000;
    if (!(s.keys & (kFire | kAim))) return 1000;
    return server.lag_comp ? 100 : server.weapon_rate;
}

// Whether a look sends it (0x4ff0): when it is not what went out last, or nothing of the player's went out for a while.
constexpr uint64_t kAimAgainMs = 500;

}  // namespace sampde::net
