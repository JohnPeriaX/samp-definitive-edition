#pragma once

#include <cmath>

#include "game/ped.h"
#include "game/rotation.h"

// Places of the server's objects: a position and a rotation in SA-MP's degrees, one relative to another, and the way
// from one to the next.
namespace sampde::rot {

// CMatrix::SetRotate of the game (0xadc6c0): first around y, then x, then z.
inline Basis from_degrees(const Vec3& degrees) {
    constexpr float kRad = 3.14159265358979f / 180.0f;
    const float sx = std::sin(degrees.x * kRad), cx = std::cos(degrees.x * kRad);
    const float sy = std::sin(degrees.y * kRad), cy = std::cos(degrees.y * kRad);
    const float sz = std::sin(degrees.z * kRad), cz = std::cos(degrees.z * kRad);
    Basis b;
    b.right = {cz * cy - sz * sx * sy, sz * cy + cz * sx * sy, -cx * sy};
    b.forward = {-sz * cx, cz * cx, sx};
    b.up = {cz * sy + sz * sx * cy, sz * sy - cz * sx * cy, cx * cy};
    return b;
}

// v, given along the axes of b.
inline Vec3 turned(const Basis& b, const Vec3& v) {
    return {b.right.x * v.x + b.forward.x * v.y + b.up.x * v.z, b.right.y * v.x + b.forward.y * v.y + b.up.y * v.z,
            b.right.z * v.x + b.forward.z * v.y + b.up.z * v.z};
}

inline Basis turned(const Basis& outer, const Basis& inner) {
    return {turned(outer, inner.right), turned(outer, inner.forward), turned(outer, inner.up)};
}

}  // namespace sampde::rot

namespace sampde::motion {

using ped::Vec3;

// A move of MoveObject: straight to the target with a constant speed, turning on the way.
struct Move {
    Vec3 to;
    float speed = 0;  // metres per second
    bool turns = false;
    rot::Quat turn;   // the rotation to end with
};

// Goes on for `seconds`. True: it has arrived.
inline bool advance(const Move& m, float seconds, Vec3& position, rot::Quat& rotation) {
    const Vec3 way = {m.to.x - position.x, m.to.y - position.y, m.to.z - position.z};
    const float left = std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
    const float step = m.speed * seconds;
    if (!(left > step)) {  // also for a speed that is no number
        position = m.to;
        if (m.turns) rotation = m.turn;
        return true;
    }
    const float part = step / left;
    position = {position.x + way.x * part, position.y + way.y * part, position.z + way.z * part};
    if (m.turns) rotation = rot::slerp(rotation, m.turn, part);
    return false;
}

// An angle in degrees in -180..180, as SA-MP keeps them.
inline float wrap_degrees(float a) {
    if (!(a == a) || a > 1e6f || a < -1e6f) return 0;  // no number
    while (a > 180.0f) a -= 360.0f;
    while (a < -180.0f) a += 360.0f;
    return a;
}

// MoveObject's turn, as SA-MP's CObject::MoveTo: each angle the short way round, `t` of it (0..1); all of it gives the
// server's angles as they are.
inline Vec3 turned(const Vec3& from, const Vec3& to, float t) {
    if (!(t < 1.0f)) return to;
    const auto part = [t](float a, float b) { return a + wrap_degrees(wrap_degrees(b) - wrap_degrees(a)) * t; };
    return {part(from.x, to.x), part(from.y, to.y), part(from.z, to.z)};
}

}  // namespace sampde::motion
