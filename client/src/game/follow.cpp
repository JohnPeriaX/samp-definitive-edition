#include "game/follow.h"

#include <algorithm>
#include <cmath>

namespace sampde::follow {
namespace {

using ped::Vec3;

constexpr float kJumpXY = 8.0f;        // farther off than this it is put there instead
constexpr float kJumpZ = 0.5f;
constexpr float kJumpZFloats = 2.0f;
constexpr float kIgnore = 0.05f;       // errors this small are left to the physics
constexpr float kPull = 0.06f;         // part of the error added to the speed
constexpr float kTurn = 0.25f;         // part of the turn made up for, per tick
constexpr float kMaxLead = 5.0f;       // ticks a packet that waited for its frame is carried on
constexpr float kGlidePull = 0.1f;
constexpr float kGlideMaxLead = 12.5f;

float pull(float speed, float error) { return std::fabs(error) > kIgnore ? speed + error * kPull : speed; }

Vec3 ahead(const Motion& m, float ticks) {
    return {m.position.x + m.speed.x * ticks, m.position.y + m.speed.y * ticks, m.position.z + m.speed.z * ticks};
}

rot::Quat turn(const rot::Quat& from, const rot::Quat& to, float ticks) {
    return rot::slerp(from, to, 1.0f - std::pow(1.0f - kTurn, std::clamp(ticks, 0.0f, 5.0f)));
}

}  // namespace

Correction glide(const Motion& now, const Packet& packet, float ticks) {
    Correction c;
    const Motion& to = packet.motion;
    const bool late = packet.age > kGlideMaxLead;  // wait for the next one at the last guess
    const Vec3 goal = ahead(to, std::clamp(packet.age, 0.0f, kGlideMaxLead));
    const Vec3 error = {goal.x - now.position.x, goal.y - now.position.y, goal.z - now.position.z};
    c.push = true;
    c.rotation = turn(now.rotation, to.rotation, ticks);
    const Vec3 speed = late ? Vec3() : to.speed;
    if (packet.first || std::fabs(error.x) > kJumpXY || std::fabs(error.y) > kJumpXY || std::fabs(error.z) > kJumpXY) {
        c.place = true;
        c.position = goal;
        c.rotation = to.rotation;
        c.speed = speed;
        return c;
    }
    c.speed = {speed.x + error.x * kGlidePull, speed.y + error.y * kGlidePull, speed.z + error.z * kGlidePull};
    return c;
}

Correction correct(const Motion& now, const Packet& packet, float ticks, bool floats) {
    Correction c;
    const Motion& to = packet.motion;
    c.rotation = turn(now.rotation, to.rotation, ticks);
    if (!packet.fresh && !packet.first) return c;

    const Vec3 goal = ahead(to, std::clamp(packet.age, 0.0f, kMaxLead));
    const Vec3 error = {goal.x - now.position.x, goal.y - now.position.y, goal.z - now.position.z};
    c.push = true;
    c.speed = to.speed;
    if (packet.first || std::fabs(error.x) > kJumpXY || std::fabs(error.y) > kJumpXY ||
        std::fabs(error.z) > (floats ? kJumpZFloats : kJumpZ)) {
        c.place = true;
        c.position = goal;
        c.rotation = to.rotation;
        return c;
    }
    c.speed = {pull(to.speed.x, error.x), pull(to.speed.y, error.y), pull(to.speed.z, error.z)};
    return c;
}

}  // namespace sampde::follow
