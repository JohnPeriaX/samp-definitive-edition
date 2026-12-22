#pragma once

#include <cmath>
#include <cstdint>

#include "game/ped.h"
#include "game/rotation.h"
#include "net/samp.h"

// The arithmetic of shots as samp.dll 0.3.7-R1 does it: what packet 206 says of one of ours, and where another
// player's bullet flies. No game code in here.
namespace sampde::shots {

using net::BulletSync;
using ped::Vec3;

// How the server wants lag made up for, as it tells at the join. kOff: no packets, every game fires the guns of all
// players by their keys. kFull: a hit is told from the middle of what was hit and turned with it, kPlace: not turned.
enum class Lag : uint32_t { kOff = 0, kFull = 1, kPlace = 2 };

constexpr Lag lag_of(uint32_t told) { return told > 2 ? Lag::kFull : static_cast<Lag>(told); }

// The ShotCompMode of SA-MP's F5 counts them in another order.
constexpr int shot_comp_mode(uint32_t told) {
    const Lag lag = lag_of(told);
    return lag == Lag::kOff ? 2 : lag == Lag::kFull ? 0 : 1;
}

// Where something stands and how it is turned.
struct Frame {
    rot::Basis turn;
    Vec3 middle;
};

inline Vec3 add(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 less(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(const Vec3& v) { return std::sqrt(dot(v, v)); }
inline bool nothing(const Vec3& v) { return v.x == 0 && v.y == 0 && v.z == 0; }
inline Vec3 vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

// A point of the world, told from the middle of something. And the other way round.
inline Vec3 offset_on(const Frame& f, const Vec3& point, Lag lag) {
    const Vec3 d = less(point, f.middle);
    if (lag != Lag::kFull) return d;
    return {dot(d, f.turn.right), dot(d, f.turn.forward), dot(d, f.turn.up)};
}
inline Vec3 point_on(const Frame& f, const Vec3& o, Lag lag) {
    if (lag != Lag::kFull) return add(f.middle, o);
    const Vec3 &r = f.turn.right, &a = f.turn.forward, &u = f.turn.up;
    return add(f.middle, {r.x * o.x + a.x * o.y + u.x * o.z, r.y * o.x + a.y * o.y + u.y * o.z,
                          r.z * o.x + a.z * o.y + u.z * o.z});
}

// The weapons whose bullets are told: from the pistol to the sniper rifle, and the minigun.
constexpr bool has_bullets(int weapon) { return (weapon >= 22 && weapon <= 34) || weapon == 38; }
constexpr int kSniper = 34;

// Servers drop packets with numbers that are none, or no places of this world.
inline bool sane(const Vec3& v) {
    constexpr float kWorld = 20000.0f;
    return std::fabs(v.x) < kWorld && std::fabs(v.y) < kWorld && std::fabs(v.z) < kWorld;  // false for NaN
}

// What the line of a shot has hit.
struct Hit {
    uint8_t kind = BulletSync::kNothing;  // a player, vehicle or object of the server's; kNothing: a wall, an actor
    uint16_t id = 0xFFFF;
    Vec3 point;
    Frame frame;                          // where that player, vehicle or object is
};

// One of our own shots (0xa06d0, 0x6980). `hit` is null for one that went into the air.
inline BulletSync told(int weapon, const Vec3& from, const Hit* hit, Lag lag) {
    BulletSync s;
    s.weapon = static_cast<uint8_t>(weapon);
    auto put = [](float (&to)[3], const Vec3& v) {
        to[0] = v.x;
        to[1] = v.y;
        to[2] = v.z;
    };
    put(s.from, from);
    if (!hit) return s;
    s.hit = hit->kind;
    s.id = hit->kind == BulletSync::kNothing ? 0xFFFF : hit->id;
    put(s.to, hit->point);
    put(s.offset, hit->kind == BulletSync::kNothing ? hit->point : offset_on(hit->frame, hit->point, lag));
    return s;
}

// Whether a packet about another player's shot can be true (0x12be0).
inline bool believable(const BulletSync& s) {
    constexpr float kBiggest = 300.0f;
    const Vec3 o = vec(s.offset);
    if (!has_bullets(s.weapon) || !sane(vec(s.from)) || !sane(vec(s.to)) || !sane(o)) return false;
    return s.hit == BulletSync::kNothing ||
           (std::fabs(o.x) <= kBiggest && std::fabs(o.y) <= kBiggest && std::fabs(o.z) <= kBiggest);
}

// The line of another player's shot (0xa08c0): through the place it hit on the target, wherever that is here by now, and
// as far on behind it. Without a target here it goes through the point it hit in the shooter's world. One that hit
// nothing stays as the game has it, along the shooter's camera. target: where what it hit is, null: not here.
struct Line {
    Vec3 start, end;
};
inline bool aim_line(const BulletSync& s, const Frame* target, Lag lag, const Vec3& shooter, Line& line) {
    constexpr float kOwnReach = 10.0f;  // its line begins at its camera or its hand
    Vec3 through;
    if (target) through = point_on(*target, vec(s.offset), lag);
    else if (!nothing(vec(s.to))) through = vec(s.to);
    else return false;
    if (length(less(vec(s.from), shooter)) < kOwnReach) line.start = vec(s.from);
    const Vec3 way = less(through, line.start);
    if (!(length(way) > 0.01f)) return false;
    line.end = add(through, way);
    return true;
}

}  // namespace sampde::shots
