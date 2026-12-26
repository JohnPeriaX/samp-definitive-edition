/*
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was
 * not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
 */

#pragma once

#include <cmath>
#include <cstdint>
#include <initializer_list>

#include "net/samp.h"

// A cheat sends numbers that are none, places beyond every map, weapons that do not exist, and SA-MP's game hung or
// crashed for everybody around. Such a packet is no news about its player: nobody takes it. Pure rules, for the tests.
namespace sampde::net::sane {

inline bool numbers(std::initializer_list<float> all) {
    for (const float v : all)
        if (!std::isfinite(v)) return false;
    return true;
}

// The world of open.mp and of SA-MP's bounds ends there.
inline bool place(float x, float y, float z) {
    constexpr float kEdge = 20000.0f;
    return numbers({x, y, z}) && std::fabs(x) <= kEdge && std::fabs(y) <= kEdge && std::fabs(z) <= 10 * kEdge;
}

// Metres in a fiftieth of a second: the fastest things of the game make three.
inline bool speed(float x, float y, float z) {
    constexpr float kMost = 100.0f;
    return numbers({x, y, z}) && std::fabs(x) <= kMost && std::fabs(y) <= kMost && std::fabs(z) <= kMost;
}

// What a player can hold; its bare hands for anything else: 19 to 21 are none, and behind the parachute come the reasons
// of deaths.
inline uint8_t weapon(uint8_t id) { return id <= 18 || (id >= 22 && id <= 46) ? id : uint8_t{0}; }
inline bool gun(int id) { return (id >= 22 && id <= 34) || id == 38; }  // it fires bullets

inline bool all(const FootSync& s) {
    return place(s.x, s.y, s.z) && numbers({s.qw, s.qx, s.qy, s.qz}) && speed(s.vx, s.vy, s.vz);
}
inline bool all(const CarSync& s) {
    return place(s.x, s.y, s.z) && numbers({s.qw, s.qx, s.qy, s.qz}) && speed(s.vx, s.vy, s.vz);
}
inline bool all(const PassengerSync& s) { return place(s.x, s.y, s.z); }
inline bool all(const EmptySync& s) {
    return place(s.x, s.y, s.z) && speed(s.vx, s.vy, s.vz) &&
           numbers({s.right[0], s.right[1], s.right[2], s.front[0], s.front[1], s.front[2], s.tx, s.ty, s.tz, s.health});
}
inline bool all(const TrailerSync& s) {
    return place(s.x, s.y, s.z) && speed(s.vx, s.vy, s.vz) && numbers({s.qw, s.qx, s.qy, s.qz, s.tx, s.ty, s.tz});
}
inline bool all(const AimSync& s) {
    return place(s.x, s.y, s.z) && numbers({s.fx, s.fy, s.fz, s.pitch}) && std::fabs(s.fx) <= 2 && std::fabs(s.fy) <= 2 &&
           std::fabs(s.fz) <= 2 && std::fabs(s.pitch) <= 10;
}
inline bool all(const BulletSync& s) {
    return place(s.from[0], s.from[1], s.from[2]) && place(s.to[0], s.to[1], s.to[2]) &&
           place(s.offset[0], s.offset[1], s.offset[2]) && gun(s.weapon) && s.hit <= BulletSync::kPlayerObject;
}

}  // namespace sampde::net::sane
