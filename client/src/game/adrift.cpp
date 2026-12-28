#include "game/adrift.h"

#include <algorithm>
#include <cmath>

namespace sampde::adrift {
namespace {

constexpr uint64_t kStillMs = 600;       // so long without moving: it has come to rest
constexpr uint64_t kSettlesMs = 5000;    // what still moves after that does so by itself
// Per tick, and metres and radians from where it rested.
struct Limits {
    float still, moves, away, height, turned;
};
constexpr Limits kOnWheels = {0.01f, 0.03f, 0.25f, 0.6f, 0.1f};
constexpr Limits kAfloat = {0.05f, 0.1f, 2.0f, 3.0f, 0.6f};

constexpr float kCoasts = 0.25f;         // per tick, 45 km/h
constexpr float kMostTurn = 1.0f;        // servers drop a packet with more

constexpr float kRestSpeed = 0.02f;
constexpr float kRestAway = 0.1f, kRestTurned = 0.05f;
constexpr float kOwnHeight = 2.5f, kOwnTilt = 0.35f;

constexpr float kTrailerNear = 0.5f, kTrailerJumpXY = 6.0f, kTrailerJumpZ = 3.0f;
constexpr float kTrailerPull = 0.025f, kIgnore = 0.05f;

float length(const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
Vec3 minus(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

bool away(const State& a, const State& b, const Limits& l) {
    const Vec3 d = minus(a.position, b.position);
    return std::hypot(d.x, d.y) > l.away || std::fabs(d.z) > l.height || rot::angle(a.rotation, b.rotation) > l.turned;
}

// Servers want them at right angles and of length 1 to the sixth digit, more than a float's arithmetic keeps.
void write_axes(const rot::Quat& rotation, float (&right)[3], float (&front)[3]) {
    const rot::Basis b = rot::to_basis(rot::normalized(rotation));
    double r[3] = {b.right.x, b.right.y, b.right.z}, f[3] = {b.forward.x, b.forward.y, b.forward.z};
    const auto dot = [](const double (&a)[3], const double (&c)[3]) { return a[0] * c[0] + a[1] * c[1] + a[2] * c[2]; };
    const auto to_one = [&dot](double (&a)[3]) {
        const double n = std::sqrt(dot(a, a));
        for (double& v : a) v /= n;
    };
    to_one(r);
    const double along = dot(r, f);
    for (int k = 0; k < 3; ++k) f[k] -= along * r[k];
    to_one(f);
    for (int k = 0; k < 3; ++k) {
        right[k] = static_cast<float>(r[k]);
        front[k] = static_cast<float>(f[k]);
    }
}

template <typename Sync>
void write_motion(const State& s, Sync& to) {
    to.x = s.position.x, to.y = s.position.y, to.z = s.position.z;
    to.vx = s.speed.x, to.vy = s.speed.y, to.vz = s.speed.z;
    const auto turn = [](float v) { return std::isfinite(v) ? std::clamp(v, -kMostTurn, kMostTurn) : 0.0f; };
    to.tx = turn(s.turn.x), to.ty = turn(s.turn.y), to.tz = turn(s.turn.z);
}

template <typename Sync>
State read_motion(const Sync& s) {
    return {{s.x, s.y, s.z}, {}, {s.vx, s.vy, s.vz}, {s.tx, s.ty, s.tz}};
}

}  // namespace

void write(const State& s, net::EmptySync& to) {
    write_motion(s, to);
    write_axes(s.rotation, to.right, to.front);
}

void write(const State& s, net::TrailerSync& to) {
    write_motion(s, to);
    const rot::Quat q = rot::normalized(rot::conjugate(s.rotation));
    to.qw = q.w, to.qx = q.x, to.qy = q.y, to.qz = q.z;
}

State read(const net::EmptySync& s) {
    State state = read_motion(s);
    rot::Basis b;
    b.right = {s.right[0], s.right[1], s.right[2]};
    b.forward = {s.front[0], s.front[1], s.front[2]};
    b.up = {b.right.y * b.forward.z - b.right.z * b.forward.y, b.right.z * b.forward.x - b.right.x * b.forward.z,
            b.right.x * b.forward.y - b.right.y * b.forward.x};
    state.rotation = rot::from_basis(b);
    return state;
}

State read(const net::TrailerSync& s) {
    State state = read_motion(s);
    state.rotation = rot::normalized(rot::conjugate({s.qw, s.qx, s.qy, s.qz}));
    return state;
}

void Watch::settles() {
    mode_ = Mode::kSettles;
    since_ = still_ = 0;
    unheard_ = false;
}

void Watch::rolls_on() {
    mode_ = Mode::kRolls;
    still_ = 0;
    strays_ = 0;
}

bool Watch::look(const State& now, bool floats, uint64_t now_ms) {
    const Limits& l = floats ? kAfloat : kOnWheels;
    const float speed = length(now.speed);
    if (speed > l.still || length(now.turn) > l.still) still_ = 0;
    else if (!still_) still_ = now_ms;
    const bool at_rest = still_ && now_ms - still_ >= kStillMs;
    if (!since_) since_ = now_ms;
    switch (mode_) {
    case Mode::kSettles:
        if (!at_rest && now_ms - since_ < kSettlesMs) return false;
        mode_ = Mode::kRests;
        rest_ = now;
        return false;
    case Mode::kRests:
        if (speed <= l.moves && !away(now, rest_, l)) return false;
        mode_ = Mode::kRolls;
        still_ = 0;
        return true;
    case Mode::kRolls:
        if (!at_rest) return true;
        mode_ = Mode::kRests;
        rest_ = now;
        return false;
    }
    return false;
}

void Watch::unheard() { unheard_ = true; }

bool Watch::astray(const Vec3& here, const Vec3& known, bool floats) {
    if (mode_ != Mode::kRests || !unheard_) return false;
    unheard_ = false;
    // Not by its height: this game's ground is not everywhere as high as SA's.
    if (std::hypot(here.x - known.x, here.y - known.y) <= (floats ? kAstrayAfloat : kAstray)) return false;
    ++strays_;
    return true;
}

Vec3 coasting(const Vec3& speed, const Vec3& told) {
    if (std::hypot(told.x, told.y) < kCoasts) return speed;
    // Slower on each axis, but never quite nothing: a zero after a zero counts as "not slower" too.
    const auto slower = [](float v, float last) {
        const float most = std::fabs(last) * 0.998f;
        return std::copysign(std::clamp(std::fabs(v), most * 0.001f, most), v);
    };
    return {slower(speed.x, told.x), slower(speed.y, told.y), speed.z};
}

State on_own_ground(const State& ours, State theirs) {
    if (std::fabs(ours.position.z - theirs.position.z) > kOwnHeight) return theirs;
    const Vec3 a = rot::to_basis(theirs.rotation).up, b = rot::to_basis(ours.rotation).up;
    const float along = a.x * b.x + a.y * b.y + a.z * b.z;
    if (along < std::cos(kOwnTilt)) return theirs;
    theirs.position.z = ours.position.z;
    // The short way from their up to ours: what is left between the two is the turn about it.
    const rot::Quat tilt = rot::normalized({1 + along, a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x});
    theirs.rotation = rot::normalized(rot::product(tilt, theirs.rotation));
    return theirs;
}

bool rests_there(const State& ours, const State& theirs) {
    return length(theirs.speed) <= kRestSpeed && length(theirs.turn) <= kRestSpeed &&
           length(minus(ours.position, theirs.position)) <= kRestAway &&
           rot::angle(ours.rotation, theirs.rotation) <= kRestTurned;
}

Correction trailer(const State& ours, const State& theirs) {
    Correction c;
    const Vec3 d = minus(theirs.position, ours.position);
    const float x = std::fabs(d.x), y = std::fabs(d.y), z = std::fabs(d.z);
    if (x <= kTrailerNear && y <= kTrailerNear && z <= kTrailerNear) return c;
    c.any = true;
    c.to = theirs;
    if (x > kTrailerJumpXY || y > kTrailerJumpXY || z > kTrailerJumpZ) {
        c.place = true;
        return c;
    }
    const auto pull = [](float speed, float error) { return std::fabs(error) > kIgnore ? speed + error * kTrailerPull : speed; };
    c.to.position = ours.position;
    c.to.speed = {pull(theirs.speed.x, d.x), pull(theirs.speed.y, d.y), pull(theirs.speed.z, d.z)};
    return c;
}

}  // namespace sampde::adrift
