#pragma once

#include <algorithm>
#include <cmath>

#include "game/ped.h"

// Rotations of vehicles. The game keeps a matrix with the axes right, forward and up; SA-MP sends the
// conjugate of the matching quaternion.
namespace sampde::rot {

using ped::Vec3;

struct Quat {
    float w = 1, x = 0, y = 0, z = 0;
};

struct Basis {
    Vec3 right{1, 0, 0}, forward{0, 1, 0}, up{0, 0, 1};
};

inline Quat conjugate(const Quat& q) { return {q.w, -q.x, -q.y, -q.z}; }

inline Quat normalized(const Quat& q) {
    const float n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    if (!(n > 0.0001f)) return {};  // also for NaN
    return {q.w / n, q.x / n, q.y / n, q.z / n};
}

inline Basis to_basis(const Quat& q) {
    Basis b;
    b.right = {1 - 2 * (q.y * q.y + q.z * q.z), 2 * (q.x * q.y + q.w * q.z), 2 * (q.x * q.z - q.w * q.y)};
    b.forward = {2 * (q.x * q.y - q.w * q.z), 1 - 2 * (q.x * q.x + q.z * q.z), 2 * (q.y * q.z + q.w * q.x)};
    b.up = {2 * (q.x * q.z + q.w * q.y), 2 * (q.y * q.z - q.w * q.x), 1 - 2 * (q.x * q.x + q.y * q.y)};
    return b;
}

inline Quat from_basis(const Basis& b) {
    const Vec3 &r = b.right, &f = b.forward, &u = b.up;
    Quat q;
    if (r.x + f.y + u.z > 0) {
        const float s = std::sqrt(1 + r.x + f.y + u.z) * 2;
        q = {s / 4, (f.z - u.y) / s, (u.x - r.z) / s, (r.y - f.x) / s};
    } else if (r.x > f.y && r.x > u.z) {
        const float s = std::sqrt(1 + r.x - f.y - u.z) * 2;
        q = {(f.z - u.y) / s, s / 4, (f.x + r.y) / s, (u.x + r.z) / s};
    } else if (f.y > u.z) {
        const float s = std::sqrt(1 + f.y - r.x - u.z) * 2;
        q = {(u.x - r.z) / s, (f.x + r.y) / s, s / 4, (u.y + f.z) / s};
    } else {
        const float s = std::sqrt(1 + u.z - r.x - f.y) * 2;
        q = {(r.y - f.x) / s, (u.x + r.z) / s, (u.y + f.z) / s, s / 4};
    }
    return normalized(q);
}

// Radians between two rotations.
inline float angle(const Quat& a, const Quat& b) {
    const float d = std::fabs(a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z);
    return 2 * std::acos(std::min(d, 1.0f));
}

inline Quat about_z(float radians) { return {std::cos(radians / 2), 0, 0, std::sin(radians / 2)}; }

// The axes of something of Unreal's in this world, which has y the other way round.
inline void unreal_axes(const Quat& q, Vec3 (&out)[3]) {
    const Basis b = to_basis(q);
    out[0] = {b.right.x, -b.right.y, b.right.z};
    out[1] = {-b.forward.x, b.forward.y, -b.forward.z};
    out[2] = {b.up.x, -b.up.y, b.up.z};
}

// From a (t = 0) the short way to b (t = 1).
inline Quat slerp(const Quat& a, Quat b, float t) {
    float d = a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z;
    if (d < 0) {
        b = {-b.w, -b.x, -b.y, -b.z};
        d = -d;
    }
    float ka = 1 - t, kb = t;
    if (d < 0.9995f) {
        const float half = std::acos(d), s = std::sin(half);
        ka = std::sin((1 - t) * half) / s;
        kb = std::sin(t * half) / s;
    }
    return normalized({a.w * ka + b.w * kb, a.x * ka + b.x * kb, a.y * ka + b.y * kb, a.z * ka + b.z * kb});
}

// a then b: the rotation that turns by b first, then by a (as the matrices A * B do with a column vector).
inline Quat product(const Quat& a, const Quat& b) {
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

// What a rotation has besides its turn about the height: how a body leans.
inline Quat lean_of(const Quat& told) {
    const Quat q = normalized(told);
    return product(about_z(-2 * std::atan2(q.z, q.w)), q);
}

// Where an object worn on a bone sits on it, in Unreal's terms (centimetres, y the other way round), from SA-MP's
// offset (metres), rotation (degrees) and scale on that bone. samp.dll (0x100aae50) takes the bone's matrix, puts its
// origin at the offset, then turns it about X, Y and Z and scales it, each time before what is there: a point of the
// object is scaled, turned about Z, Y, X, then placed by the bone. This game's bones are SA's with y mirrored, so the
// turns about X and Z go the other way.
struct Worn {
    Quat rotation;
    float location[3] = {}, scale[3] = {1, 1, 1};
};
inline Worn worn_on_bone(const float offset[3], const float degrees[3], const float scale[3]) {
    const auto turn = [](float deg, int axis) {
        const float half = deg * 3.14159265358979f / 360.0f;
        Quat q{std::cos(half), 0, 0, 0};
        (axis == 0 ? q.x : axis == 1 ? q.y : q.z) = std::sin(half);
        return q;
    };
    Worn w;
    w.rotation = normalized(product(product(turn(-degrees[0], 0), turn(degrees[1], 1)), turn(-degrees[2], 2)));
    w.location[0] = offset[0] * 100;
    w.location[1] = -offset[1] * 100;
    w.location[2] = offset[2] * 100;
    for (int i = 0; i < 3; ++i) w.scale[i] = scale[i];
    return w;
}

}  // namespace sampde::rot
