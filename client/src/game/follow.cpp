#include "game/follow.h"

#include <algorithm>
#include <cmath>
#include <utility>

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
constexpr float kRare = 12.0f;         // ticks between packets the physics cannot fill
constexpr float kShortestLead = 12.5f, kLongestLead = 75.0f;  // ticks the last packet carries it on
constexpr float kSlowsDown = 40.0f;    // ticks until it stands after that, if no other one comes
constexpr float kOnlyMoving = 0.1f;    // per tick, 18 km/h: from here on the way tells the turn
constexpr float kMostLate = 10.0f;     // ticks off its time: a break, not the network's ups and downs
constexpr float kLate = 2.0f;          // ticks off its time that count,
constexpr int kLateInARow = 3;         // for so many packets on end the way through the network has become another one
constexpr float kLongestTurn = 1.5f;   // radians between two packets: more may have been the other way round
constexpr float kTurnsOn = 8.0f;       // ticks a turn goes on after a packet
constexpr float kUpright = 0.7f;       // how far up the roof points: below that it rolls over, no heading to speak of
constexpr float kHit = 0.1f;           // radians per tick it turned by itself off the driver's turn: something hit it
constexpr float kSteepest = 0.6f;      // a car that is behind is not at another height if this climb explains it,
constexpr float kMostClimb = 1.5f;     // up to there
constexpr float kMissing = 3.0f;       // so much higher at most the ground may be that this game does not have
constexpr float kAway = 2.5f;          // metres that are made good within a second, unless something is in its way:
constexpr int kAwayInARow = 10;        // after so many packets it is put there
constexpr float kTakesOff = 0.06f;     // per tick its driver goes up faster than it does: a jump
constexpr float kEases = 2.0f;         // ticks in which most of a packet's change of speed is there; all at once is a jerk
constexpr float kMostLeft = 0.07f;     // units per tick that may still be missing after a frame: a crash is not soft
constexpr float kPullUp = 0.12f;       // as kPull, for the height of what is in the air
float g_gravity = 0.008f;              // per tick and tick

constexpr double kSilent = 150;        // ticks without a packet: a player on foot stands still
constexpr float kFootLead = 12.5f;     // ticks its last packet carries it on,
constexpr float kFallLead = 40.0f;     // and through the air: down from ten metres
constexpr float kStops = 9.0f;         // ticks in which most of its speed is gone once it lets go of the keys
constexpr float kFaceOn = 5.0f, kFaceShare = 0.7f;  // ticks it goes on turning, and how much of that is believed
constexpr float kFace = 0.35f;         // as kTurn
constexpr float kLookSpring = 1.2f;    // how fast the aim gets to where the packets say, per tick
constexpr float kLookShare = 0.8f;     // as kFaceShare
constexpr float kLookBack = 2.5f;      // ticks in which it is back there when no other packet comes
constexpr float kRound = 6.2831853f;

float longest_lead(const Track& t) { return std::clamp(t.every * 1.5f, kShortestLead, kLongestLead); }

float pull(float speed, float error) { return std::fabs(error) > kIgnore ? speed + error * kPull : speed; }

Vec3 ahead(const Motion& m, float ticks) {
    return {m.position.x + m.speed.x * ticks, m.position.y + m.speed.y * ticks, m.position.z + m.speed.z * ticks};
}

rot::Quat turn(const rot::Quat& from, const rot::Quat& to, float share, float ticks) {
    return rot::slerp(from, to, 1.0f - std::pow(1.0f - share, std::clamp(ticks, 0.0f, 5.0f)));
}

// A rotation as an axis as long as the angle, the short way, and back.
Vec3 axis_of(rot::Quat q) {
    if (q.w < 0) q = {-q.w, -q.x, -q.y, -q.z};
    const float s = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
    const float k = s > 1e-5f ? 2 * std::atan2(s, q.w) / s : 2.0f;
    return {q.x * k, q.y * k, q.z * k};
}

rot::Quat about(const Vec3& axis) {
    const float angle = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
    const float k = angle > 1e-5f ? std::sin(angle / 2) / angle : 0.5f;
    return rot::normalized({std::cos(angle / 2), axis.x * k, axis.y * k, axis.z * k});
}

Vec3 plus(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 minus(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }

// A spring with just as much damping as it needs, for `ticks`: `off` the place, `speed` against it; w: how fast.
void settle(Vec3& off, Vec3& speed, float w, float ticks) {
    const float fade = std::exp(-w * ticks);
    const auto one = [&](float& o, float& s) {
        const float way = (s + w * o) * ticks;
        o = (o + way) * fade;
        s = (s - w * way) * fade;
    };
    one(off.x, speed.x), one(off.y, speed.y), one(off.z, speed.z);
}

}  // namespace

void add(Track& t, const Motion& m, double now, float moves, float known) {
    if (!t.any) {
        t = {};
        t.any = true;
        t.last = m;
        t.came = t.due = now;
        return;
    }
    const float passed = static_cast<float>(std::clamp(now - t.came, 0.0, 1000.0));
    // A pause counts at once: better too long a guess than one that stops too early.
    const float a = std::clamp(passed, 1.0f, 2 * kLongestLead);
    t.every += (a - t.every) * (a > t.every ? 0.5f : 0.2f);
    // Packets come early and late, up to a metre or two at speed. How long the driver took is in the way itself.
    float took = passed;
    const Vec3 way = {m.position.x - t.last.position.x, m.position.y - t.last.position.y, m.position.z - t.last.position.z};
    const Vec3 mean = {(m.speed.x + t.last.speed.x) / 2, (m.speed.y + t.last.speed.y) / 2, (m.speed.z + t.last.speed.z) / 2};
    const float squared = mean.x * mean.x + mean.y * mean.y + mean.z * mean.z;
    if (known) {
        if (known > 0 && std::fabs(known - passed) < kMostLate) took = known;
    } else if (squared > moves * moves) {
        const float by_way = (way.x * mean.x + way.y * mean.y + way.z * mean.z) / squared;
        if (by_way > 0 && std::fabs(by_way - passed) < kMostLate) took = by_way;
    }
    t.before = t.last;
    t.last = m;
    t.between = passed > 2 * kLongestLead ? 0 : took;
    t.came = now;
    t.due += took;
    const double late = now - t.due;
    if (std::fabs(late) > kMostLate) {
        t.due = now;
        t.late = 0;
        return;
    }
    const int side = late > kLate ? 1 : late < -kLate ? -1 : 0;
    t.late = side && side * t.late >= 0 ? t.late + side : side;
    t.due += late * (std::abs(t.late) >= kLateInARow ? 0.5 : 0.1);
}

namespace {

// Where the driver is `time` ticks after the last packet: on in the same curve, faster or slower by the same rate, but
// not into the other direction. turning: how it turns there.
Motion carried_on(const Track& t, float time, Vec3& turning) {
    Motion m = t.last;
    turning = {};
    const float rate = t.between > 0.5f ? 1 / t.between : 0.0f;
    const float change = std::min(time, t.between);  // nobody turns or brakes for ever
    const auto going_on = [&](float from, float to, float after) {
        const float then = to + (to - from) * rate * after;
        return then * to <= 0 ? 0.0f : then;
    };
    const float was = std::hypot(t.before.speed.x, t.before.speed.y), is = std::hypot(m.speed.x, m.speed.y);
    const bool moving = was > kOnlyMoving && is > kOnlyMoving;
    const float course = std::atan2(m.speed.y, m.speed.x);
    float turned = moving ? course - std::atan2(t.before.speed.y, t.before.speed.x) : 0.0f;
    turned = std::remainder(turned, 6.2831853f);
    if (std::fabs(turned) > kLongestTurn) turned = 0;
    const auto speed_at = [&](float after) -> Vec3 {
        after = std::min(after, change);
        const float z = going_on(t.before.speed.z, t.last.speed.z, after);
        if (!moving)
            return {going_on(t.before.speed.x, t.last.speed.x, after), going_on(t.before.speed.y, t.last.speed.y, after), z};
        const float now = going_on(was, is, after), angle = course + turned * rate * after;
        return {std::cos(angle) * now, std::sin(angle) * now, z};
    };
    constexpr int kSteps = 6;
    const float step = time / kSteps;
    for (int i = 0; i < kSteps && time > 0; ++i) {
        const Vec3 v = speed_at((static_cast<float>(i) + 0.5f) * step);
        m.position = {m.position.x + v.x * step, m.position.y + v.y * step, m.position.z + v.z * step};
    }
    if (time < 0) m.position = ahead(t.last, time);
    m.speed = speed_at(std::max(time, 0.0f));
    if (rate > 0 && rot::angle(t.before.rotation, t.last.rotation) < kLongestTurn) {
        const Vec3 all = axis_of(rot::product(t.last.rotation, rot::conjugate(t.before.rotation)));
        const float share = std::max(change, 0.0f) * rate;
        m.rotation = rot::product(about({all.x * share, all.y * share, all.z * share}), t.last.rotation);
        if (time <= change) turning = {all.x * rate, all.y * rate, all.z * rate};
    }
    return m;
}

}  // namespace

Correction glide(const Motion& now, const Track& track, const Frame& frame, Glider& glider) {
    Correction c;
    const float ticks = std::clamp(frame.ticks, 0.1f, 5.0f);
    const float lead = longest_lead(track), age = static_cast<float>(std::clamp(frame.time - track.due, -5.0, 1000.0));
    Vec3 turning;
    // Nothing heard for long: it comes to rest a little further on its way.
    const float late = std::clamp((age - lead) / kSlowsDown, 0.0f, 1.0f), left = 1 - late;
    Motion goal = carried_on(track, std::min(age, lead) + kSlowsDown * (late - late * late / 2), turning);
    goal.speed = {goal.speed.x * left, goal.speed.y * left, goal.speed.z * left};
    turning = {turning.x * left, turning.y * left, turning.z * left};
    const Vec3 error = minus(now.position, goal.position);
    const auto length = [](const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); };
    // One that stopped or started between two packets is off by a good part of that way.
    const float jump = std::max(kJumpXY, std::max(length(track.last.speed), length(track.before.speed)) * track.every * 0.75f);
    c.push = true;
    if (frame.first || std::fabs(error.x) > jump || std::fabs(error.y) > jump || std::fabs(error.z) > jump) {
        c.place = true;
        c.position = goal.position;
        c.rotation = goal.rotation;
        c.speed = goal.speed;
        glider = {goal.speed, turning, goal.speed, turning, track.came, true};
        return c;
    }
    if (!glider.on) glider = {now.speed, {}, goal.speed, turning, track.came, true};
    // Against the curve: the same as in the last frame, or, with a new packet, against the new curve.
    const bool same = glider.packet == track.came;
    Vec3 speed = minus(glider.speed, same ? glider.way_speed : goal.speed);
    Vec3 turn_speed = minus(glider.turn, same ? glider.way_turn : turning);
    Vec3 off = error, twisted = axis_of(rot::product(now.rotation, rot::conjugate(goal.rotation)));
    // About as slow as the packets come.
    const float w = std::clamp(3.0f / std::max(track.every, 1.0f), 0.05f, 0.35f);
    settle(off, speed, w, ticks);
    settle(twisted, turn_speed, w, ticks);
    const Vec3 way = minus(off, error);  // what is to go in this frame, on top of the curve's own
    c.speed = {goal.speed.x + way.x / ticks, goal.speed.y + way.y / ticks, goal.speed.z + way.z / ticks};
    c.rotation = rot::product(about(twisted), goal.rotation);
    glider = {plus(speed, goal.speed), plus(turn_speed, turning), goal.speed, turning, track.came, true};
    return c;
}

bool glides(bool aircraft, bool ground, const Track& track) { return aircraft || !ground || track.every > kRare; }

namespace {

// It turns on as its driver did last, from what it was given in the last frame: the physics here turns a car a little
// less or more. How it tilts is the work of its own wheels.
rot::Quat turned_on(const rot::Quat& now, float turning, float ticks, const Turner& turner) {
    if (!turner.on || rot::to_basis(now).up.z < kUpright) return now;
    const float by_itself = axis_of(rot::product(now, rot::conjugate(turner.set))).z;
    if (std::fabs(by_itself - turning * ticks) > kHit * ticks) return now;
    return rot::product(about({0, 0, turning * ticks - by_itself}), now);
}

// Between its last two packets the driver did nothing but fall.
bool falls(const Track& t) {
    return t.between > 0.5f && (t.last.speed.z - t.before.speed.z) / t.between < -g_gravity / 2;
}

}  // namespace

void set_gravity(float per_tick) { g_gravity = per_tick; }

float gravity() { return g_gravity; }

namespace {

// The share of a change of speed that is due in this frame.
Vec3 eased(Vec3& left, float ticks) {
    const float all = std::sqrt(left.x * left.x + left.y * left.y + left.z * left.z);
    if (all < 0.0005f) return std::exchange(left, Vec3{});
    const float stays = std::min(std::exp(-ticks / kEases), kMostLeft / all);
    const Vec3 due = {left.x * (1 - stays), left.y * (1 - stays), left.z * (1 - stays)};
    left = {left.x * stays, left.y * stays, left.z * stays};
    return due;
}

}  // namespace

Correction correct(const Motion& now, const Track& track, const Frame& frame, const Body& body, Turner& turner) {
    Correction c;
    const Motion& to = track.last;
    const float ticks = std::clamp(frame.ticks, 0.1f, 5.0f);
    const float since = static_cast<float>(std::clamp(frame.time - track.due, -1000.0, 1000.0));
    Vec3 turning;
    const rot::Quat facing = carried_on(track, std::clamp(since, -kMaxLead, kTurnsOn), turning).rotation;
    if (since > kTurnsOn) turning = {};
    c.rotation = frame.first ? facing : turn(turned_on(now.rotation, turning.z, ticks, turner), facing, kTurn, ticks);
    turner.set = c.rotation;
    turner.on = true;
    if (!frame.fresh && !frame.first) {
        if (turner.push.x != 0 || turner.push.y != 0 || turner.push.z != 0) {
            c.push = true;
            c.speed = plus(now.speed, eased(turner.push, ticks));
        }
        return c;
    }

    const Vec3 goal = ahead(to, std::clamp(since, -kMaxLead, kMaxLead));
    const Vec3 error = minus(goal, now.position);
    const float across = std::hypot(error.x, error.y), flat = std::hypot(to.speed.x, to.speed.y);
    // On a slope one that is a little behind is lower as well: that is not another height. off: what is.
    const float slope = flat > kOnlyMoving ? std::clamp(to.speed.z / flat, -1.0f, 1.0f) : 0.0f;
    const float off = flat > kOnlyMoving ? error.z - slope * (error.x * to.speed.x + error.y * to.speed.y) / flat : error.z;
    const float height = std::fabs(body.floats ? error.z : off);
    const bool jumps = !body.floats && off > kIgnore && to.speed.z - now.speed.z > kTakesOff;
    const bool stands = body.stands && !body.floats && !jumps;
    // Some of the ground is higher here than where its driver is: put there it would be in it, and thrown out again.
    const bool higher = stands && off < -kJumpZ && height < kMissing && across <= kAway && body.buried && body.buried(goal);
    turner.away = across > kAway || (height > kJumpZ && !body.floats && !higher) ? turner.away + 1 : 0;
    const bool blocked = turner.away > kAwayInARow;
    float most = kJumpZFloats;
    if (blocked) most = kJumpZ;
    else if (stands) most = std::max(kJumpZ, std::min(kSteepest * across, kMostClimb));
    bool apart = (height > most && !higher) || (blocked && across > kAway);
    // The ground its driver has there may be missing in this game, or lower: it stays on the one it is on.
    if (apart && stands && across <= kAway && height < kMissing && !falls(track) && body.solid && !body.solid(goal)) apart = false;

    c.push = true;
    c.speed = to.speed;
    if (frame.first || apart || std::fabs(error.x) > kJumpXY || std::fabs(error.y) > kJumpXY) {
        c.place = true;
        c.position = goal;
        c.rotation = turner.set = facing;
        turner.away = 0;
        turner.push = {};
        return c;
    }
    c.speed = {pull(to.speed.x, error.x), pull(to.speed.y, error.y), pull(to.speed.z, error.z)};
    // The heights of the roads here are not quite its driver's: its wheels know better.
    if (stands) c.speed.z = now.speed.z;
    else if (!body.floats) c.speed.z = to.speed.z + off * kPullUp;
    turner.push = minus(c.speed, now.speed);
    // What it loses of its way while the change comes, it makes up for until the next packet.
    const float more = 1 + std::min(kEases / std::max(track.every, 1.0f), 1.0f);
    turner.push = {turner.push.x * more, turner.push.y * more, turner.push.z * more};
    c.speed = plus(now.speed, eased(turner.push, ticks));
    return c;
}

Walk walk(const Track& t, double time, bool stops, bool falling) {
    const Motion& m = t.last;
    Walk w;
    w.position = m.position;
    w.stale = time - t.came > kSilent;
    if (w.stale) return w;
    const float since = static_cast<float>(std::clamp(time - t.due, -static_cast<double>(kMaxLead), kSilent));
    const float lead = std::min(since, falling ? kFallLead : kFootLead);
    w.position = ahead(m, lead);
    if (falling) {
        w.position.z -= 0.5f * g_gravity * lead * lead;
        if (since <= kFallLead) w.speed = {m.speed.x, m.speed.y, m.speed.z - g_gravity * lead};
        return w;
    }
    if (stops && since > 0) {
        const float left = std::exp(-since / kStops), way = kStops * (1 - left);
        w.position.x = m.position.x + m.speed.x * way;
        w.position.y = m.position.y + m.speed.y * way;
        w.speed = {m.speed.x * left, m.speed.y * left, since > kFootLead ? 0.0f : m.speed.z};
    } else if (since <= kFootLead) {  // else it is late: it waits at the last guess
        w.speed = m.speed;
    }
    return w;
}

float face(float now, const Track& t, double time, float ticks, bool aims) {
    const auto heading = [](const rot::Quat& q) {
        const Vec3 forward = rot::to_basis(q).forward;
        return std::atan2(-forward.x, forward.y);
    };
    float to = heading(t.last.rotation);
    if (!aims && t.between > 0.5f) {
        const float turned = std::remainder(to - heading(t.before.rotation), kRound);
        const float since = static_cast<float>(std::clamp(time - t.due, 0.0, static_cast<double>(std::min(kFaceOn, t.between))));
        if (std::fabs(turned) < kLongestTurn) to += turned / t.between * since * kFaceShare;
    }
    const float share = 1 - std::pow(1 - kFace, std::clamp(ticks, 0.0f, 5.0f));
    return std::remainder(now + std::remainder(to - now, kRound) * share, kRound);
}

void look(Gaze& g, const Look& l, double now, bool begins) {
    if (begins || !g.any) {
        g = {};
        g.any = true;
        g.last = g.now = l;
        g.came = g.due = now;
        return;
    }
    const float passed = static_cast<float>(std::clamp(now - g.came, 0.0, 1000.0));
    // One that holds still says nothing for a while: the next packet comes as soon as it moves again.
    const bool rested = passed > 2 * g.every + kLate;
    if (!rested) g.every += (std::clamp(passed, 1.0f, 15.0f) - g.every) * 0.2f;
    g.turning = {std::remainder(l.heading - g.last.heading, kRound) / g.every, (l.up - g.last.up) / g.every,
                 (l.tilt - g.last.tilt) / g.every};
    g.last = l;
    g.came = now;
    g.due += g.every;
    const double late = now - g.due;
    if (rested || std::fabs(late) > kMostLate) g.due = now;
    else g.due += late * 0.1;
}

void gaze(Gaze& g, double time, float ticks) {
    if (!g.any) return;
    ticks = std::clamp(ticks, 0.0f, 5.0f);
    // The turn goes on until the next packet. When that stays away the player holds still, where the last one said: an
    // aim that does not change is not told for half a second.
    const float since = static_cast<float>(std::clamp(time - g.due, 0.0, kSilent));
    const float on = std::min(since, g.every) * kLookShare * std::clamp(1 - (since - g.every - kLate) / kLookBack, 0.0f, 1.0f);
    const Look to = {g.last.heading + g.turning.x * on, g.last.up + g.turning.y * on, g.last.tilt + g.turning.z * on, {}};
    Vec3 off = {std::remainder(g.now.heading - to.heading, kRound), g.now.up - to.up, g.now.tilt - to.tilt};
    settle(off, g.speed, kLookSpring, ticks);
    g.now.heading = std::remainder(to.heading + off.x, kRound);
    g.now.up = std::clamp(to.up + off.y, -1.55f, 1.55f);
    g.now.tilt = to.tilt + off.z;
    const float share = 1 - std::pow(1 - kFace, ticks);
    const Vec3 way = minus(g.last.from, g.now.from);
    g.now.from = plus(g.now.from, {way.x * share, way.y * share, way.z * share});
}

namespace {

rot::Basis basis_of(float heading, float up) {
    const float s = std::sin(heading), c = std::cos(heading), su = std::sin(up), cu = std::cos(up);
    return {{c, s, 0}, {-s * cu, c * cu, su}, {s * su, -c * su, cu}};
}

}  // namespace

Look look_of(const Vec3& front, const Vec3& camera, float tilt, const Vec3& player) {
    Look l;
    l.heading = std::atan2(-front.x, front.y);
    l.up = std::atan2(front.z, std::hypot(front.x, front.y));
    l.tilt = tilt;
    const rot::Basis b = basis_of(l.heading, l.up);
    const Vec3 d = minus(camera, player);
    const auto along = [&](const Vec3& a) { return d.x * a.x + d.y * a.y + d.z * a.z; };
    l.from = {along(b.right), along(b.forward), along(b.up)};
    return l;
}

void camera_of(const Look& l, const Vec3& player, Vec3& front, Vec3& camera) {
    const rot::Basis b = basis_of(l.heading, l.up);
    front = b.forward;
    camera = {player.x + b.right.x * l.from.x + b.forward.x * l.from.y + b.up.x * l.from.z,
              player.y + b.right.y * l.from.x + b.forward.y * l.from.y + b.up.y * l.from.z,
              player.z + b.right.z * l.from.x + b.forward.z * l.from.y + b.up.z * l.from.z};
}

}  // namespace sampde::follow
