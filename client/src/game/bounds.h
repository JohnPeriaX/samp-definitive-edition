/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was
 * not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#pragma once

#include "game/ped.h"

// The edge of the world the server allows (SetPlayerWorldBounds), as samp.dll 0x9aa60 keeps it: who is past it is thrown
// back with a hop. Pure rules, for the tests.
namespace sampde::bounds {

struct Bounds {
    float max_x = 20000.0f, min_x = -20000.0f, max_y = 20000.0f, min_y = -20000.0f;
};

// SA-MP's way to switch them off: bounds that hold the whole map.
constexpr bool any(const Bounds& b) {
    return !(b.max_x >= 20000.0f && b.min_x <= -20000.0f && b.max_y >= 20000.0f && b.min_y <= -20000.0f);
}

// True if `at` is past an edge, one edge at a time in samp.dll's order: `speed` (metres a tick) turns back then. A little
// step past it is taken back too, so that nobody creeps out. Who is farther out, because the server has just drawn the
// bounds, is not put elsewhere: that would be a teleport.
inline bool push_back(const Bounds& b, ped::Vec3& at, ped::Vec3& speed) {
    constexpr float kBack = 0.2f, kUp = 0.1f, kLift = 0.04f, kStep = 2.0f;
    const auto turn = [&](float& place, float& along, float edge, float way) {
        if (along != 0) along = kBack * way, speed.z = kUp;
        if ((edge - place) * way < kStep) place = edge;
        at.z += kLift;
        return true;
    };
    if (at.x > b.max_x) return turn(at.x, speed.x, b.max_x, -1.0f);
    if (at.x < b.min_x) return turn(at.x, speed.x, b.min_x, 1.0f);
    if (at.y > b.max_y) return turn(at.y, speed.y, b.max_y, -1.0f);
    if (at.y < b.min_y) return turn(at.y, speed.y, b.min_y, 1.0f);
    return false;
}

}  // namespace sampde::bounds
