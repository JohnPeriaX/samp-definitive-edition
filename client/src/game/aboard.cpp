#include "game/aboard.h"

#include <algorithm>
#include <cmath>

namespace sampde::aboard {
namespace {

using ped::Vec3;

constexpr float kStep = 1.5f;         // ticks between two places that are kept
constexpr float kFastest = 3.0f;      // per tick; more is no way it went: it was put somewhere else
constexpr float kFeet = 1.0f;         // metres from the middle of a ped to the ground
constexpr float kLately = 25.0f;      // ticks
constexpr float kStill = 0.3f;        // metres in that time
constexpr float kMostBehind = 45.0f, kMostAhead = 6.0f;  // ticks
constexpr float kFast = 0.3f;         // per tick, 54 km/h: no legs do that
constexpr float kFlying = 0.5f;       // one packet is enough to know it
constexpr float kSlow = 0.06f;
constexpr int kFits = 2, kStrays = 3;  // packets in a row
constexpr float kBeside = 0.3f, kBesideHeld = 0.7f;  // metres beside the body: to get on a vehicle that moves, to stay on it
constexpr float kStandsOn = 1.3f, kJumps = 1.9f, kJumpsHeld = 2.4f;  // metres of its middle above the roof
constexpr float kOffRoad = 0.45f, kOffRoadHeld = 0.15f;  // of its feet above the wheels, which the body's box ends with
constexpr float kExactly = 0.5f, kWalking = 0.3f, kStanding = 0.04f;  // of what a packet says about height and side
// What is known to begin with, and how it blurs with every tick: squares of metres and of ticks.
constexpr float kBehindUnsure = 100.0f, kBehindDrifts = 0.02f;
constexpr float kGuess = 1.0f, kDrifts = 0.0002f, kSteps = 0.02f, kStray = 0.3f;
constexpr float kPlaceNoise = 0.015f, kTimeNoise = 2.0f;  // of a packet
constexpr float kBelieved = 9.0f;     // three times its usual error is no error
constexpr float kGlides = 3.0f;       // metres it goes to its place, farther off it is put there
constexpr float kSettles = 0.85f;     // so much of the way is left after a tick
constexpr float kLegs = 0.3f;         // per tick: nobody runs faster
constexpr float kNewPace = 0.35f;     // of the pace between two packets: their times are not exact
constexpr float kGoesOn = 6.0f;       // ticks somebody who walks goes on by the last packet,
constexpr float kTrails = 6.0f;       // and as many it is shown behind the place it is on the way to, see kSettles
constexpr float kRound = 6.2831853f;

Vec3 minus(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(const Vec3& a) { return std::sqrt(dot(a, a)); }
Vec3 between(const Vec3& a, const Vec3& b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

Pose between(const Pose& a, const Pose& b, float t) {
    return {a.time + (b.time - a.time) * t, between(a.position, b.position, t), rot::slerp(a.rotation, b.rotation, t)};
}

float heading_of(const rot::Quat& q) {
    const Vec3 f = rot::to_basis(q).forward;
    return std::atan2(-f.x, f.y);
}

}  // namespace

Vec3 into(const Pose& p, const Vec3& world) {
    const rot::Basis b = rot::to_basis(p.rotation);
    const Vec3 d = minus(world, p.position);
    return {dot(d, b.right), dot(d, b.forward), dot(d, b.up)};
}

Vec3 out_of(const Pose& p, const Vec3& at) {
    const rot::Basis b = rot::to_basis(p.rotation);
    return {p.position.x + b.right.x * at.x + b.forward.x * at.y + b.up.x * at.z,
            p.position.y + b.right.y * at.x + b.forward.y * at.y + b.up.y * at.z,
            p.position.z + b.right.z * at.x + b.forward.z * at.y + b.up.z * at.z};
}

void Trail::add(const Pose& now) {
    if (count_ > 0) {
        const Pose& last = (*this)[0];
        const float ticks = static_cast<float>(now.time - last.time);
        if (ticks < 0 || length(minus(now.position, last.position)) > 1 + kFastest * std::min(ticks, kLately)) count_ = 0;
    }
    if (count_ < 2 || now.time - (*this)[1].time >= kStep) {
        newest_ = (newest_ + kMost - 1) % kMost;
        count_ = std::min(count_ + 1, kMost);
    }
    poses_[static_cast<size_t>(newest_)] = now;
}

Pose Trail::before(float ticks) const {
    if (count_ == 0) return {};
    if (ticks < 0) {
        Pose p = (*this)[0];
        const Vec3 v = speed(0);
        p.time -= ticks;
        p.position = {p.position.x - v.x * ticks, p.position.y - v.y * ticks, p.position.z - v.z * ticks};
        return p;
    }
    const double when = (*this)[0].time - ticks;
    for (int k = 1; k < count_; ++k) {
        const Pose &newer = (*this)[k - 1], &older = (*this)[k];
        if (older.time > when) continue;
        const double all = newer.time - older.time;
        return between(newer, older, all > 1e-6 ? static_cast<float>(std::clamp((newer.time - when) / all, 0.0, 1.0)) : 0.0f);
    }
    return (*this)[count_ - 1];
}

float Trail::way(float ticks) const { return count_ ? length(minus((*this)[0].position, before(ticks).position)) : 0.0f; }

Vec3 Trail::speed(float ago) const {
    if (count_ < 2) return {};
    const Pose newer = before(std::max(ago - 3, 0.0f)), older = before(std::max(ago - 3, 0.0f) + 6);
    const float ticks = static_cast<float>(newer.time - older.time);
    if (ticks < 0.5f) return {};
    const Vec3 d = minus(newer.position, older.position);
    return {d.x / ticks, d.y / ticks, d.z / ticks};
}

bool carries(const Trail& trail) { return trail.way(kLately) > kStill || length(trail.speed(0)) > 0.02f; }

namespace {

// What a packet says of a vehicle, seen so many ticks ago.
struct Seen {
    Vec3 at;                // on it
    Vec3 speed;             // it had then
    float heading = 0;
    float fast = 0, along = 0;  // that speed, flat; and to its front
    bool still = false;     // it has not moved lately
};

Seen seen(const Trail& trail, const Packet& p, float behind) {
    Seen s;
    const float ago = std::clamp(static_cast<float>(trail[0].time - p.time) + behind, -kMostAhead, kMostBehind);
    const Pose then = trail.before(ago);
    s.at = into(then, p.place);
    s.speed = trail.speed(std::max(ago, 0.0f));
    s.heading = heading_of(then.rotation);
    s.fast = std::hypot(s.speed.x, s.speed.y);
    s.along = dot(s.speed, rot::to_basis(then.rotation).forward);
    s.still = trail.way(kLately) < kStill;
    return s;
}

// Its side, its height and its speed are those of somebody on the vehicle. held: it has been on it until now.
bool fits(const Seen& s, const Size& size, const Packet& p, bool held) {
    const float beside = held ? kBesideHeld : s.still ? 0.0f : kBeside;
    const float above = held ? kJumpsHeld : s.still ? kStandsOn : kJumps, feet = s.at.z - kFeet;
    if (s.at.x < size.low.x - beside || s.at.x > size.high.x + beside || s.at.z > size.high.z + above) return false;
    if (s.still && (s.at.y < size.low.y - beside || s.at.y > size.high.y + beside)) return false;
    // Beside it or behind it somebody stands on the road.
    if (feet < size.low.z + (held ? kOffRoadHeld : s.fast > kFast ? -kOffRoad : kOffRoad)) return false;
    if (s.fast < kSlow) return held || s.still;
    const float along = (p.speed.x * s.speed.x + p.speed.y * s.speed.y) / s.fast;
    const float across = std::fabs(p.speed.x * s.speed.y - p.speed.y * s.speed.x) / s.fast;
    if (held) return along > 0.3f * s.fast - 0.03f;
    if (s.fast > kFast) return along > 0.35f * s.fast && along < 2.5f * s.fast && across < 0.35f * s.fast + 0.1f;
    return !p.walks && along > 0.5f * s.fast && along < 1.5f * s.fast + 0.03f && across < 0.06f;
}

// How far to the front it stands and how far behind its packets are, by one more of them. False: that is not to be believed.
bool learn(Stand& s, const Seen& now) {
    // A tick more behind, and the place is told `along` more to the front.
    const float off = now.at.y - s.at.y, v = now.along;
    const float a = s.unsure_at - v * s.both, b = s.both - v * s.unsure_behind;
    const float usual = a - v * b + kPlaceNoise + v * v * kTimeNoise;
    if (off * off > kBelieved * usual) return false;
    const float to_at = a / usual, to_behind = b / usual;
    s.at.y += to_at * off;
    s.behind = std::clamp(s.behind + to_behind * off, -kMostAhead, kMostBehind);
    s.unsure_at -= to_at * a;
    s.unsure_behind -= to_behind * b;
    s.both -= to_at * b;
    return true;
}

}  // namespace

float front_of(const Size& size, const Top& top, float right, float feet, float share) {
    constexpr int kPlaces = 15;
    const float from = size.low.y + 0.25f, to = size.high.y - 0.25f;
    std::array<float, kPlaces> off{};
    float best = 1e9f;
    for (int k = 0; k < kPlaces; ++k) {
        float up = 0;
        const bool any = top && top(std::clamp(right, size.low.x + 0.1f, size.high.x - 0.1f),
                                    from + (to - from) * static_cast<float>(k) / (kPlaces - 1), up);
        off[static_cast<size_t>(k)] = any ? std::fabs(up - feet) : 1e9f;
        best = std::min(best, off[static_cast<size_t>(k)]);
    }
    if (best > 0.8f) return 0;
    int count = 0;
    for (const float o : off) count += o <= best + 0.12f;
    int nth = std::clamp(static_cast<int>(share * static_cast<float>(count)), 0, count - 1);
    for (int k = 0; k < kPlaces; ++k) {
        if (off[static_cast<size_t>(k)] <= best + 0.12f && nth-- == 0) return from + (to - from) * static_cast<float>(k) / (kPlaces - 1);
    }
    return 0;
}

bool tell(Stand& s, int id, const Trail& trail, const Size& size, const Packet& p, const Top& top) {
    if (!trail.count()) return false;
    if (s.on != id || s.told) {
        Stand n;
        n.on = id;
        n.behind = kUsuallyBehind;
        n.unsure_behind = kBehindUnsure;
        Seen now = seen(trail, p, n.behind);
        bool good = fits(now, size, p, false);
        if (good && now.still) {
            n.at = now.at;
            n.unsure_at = kPlaceNoise;
        } else if (good) {
            n.at.y = front_of(size, top, now.at.x, now.at.z - kFeet, p.share);
            n.unsure_at = kGuess;
            good = learn(n, now);
            now = seen(trail, p, n.behind);
            n.at.x = now.at.x, n.at.z = now.at.z;
        }
        if (!good) {
            if (s.maybe == id) s.maybe = -1, s.fits = 0;
            return false;
        }
        s.fits = s.maybe == id ? s.fits + 1 : 1;
        s.maybe = id;
        if (s.fits < kFits && now.fast < kFlying) return false;
        n.turned = std::remainder(p.heading - now.heading, kRound);
        n.last = p.time;
        n.packets = 1;
        s = n;
        return true;
    }
    const float ticks = std::clamp(static_cast<float>(p.time - s.last), 0.0f, kLately);
    s.last = p.time;
    s.unsure_at += ticks * (p.walks ? kSteps : kDrifts);
    s.unsure_behind = std::min(s.unsure_behind + ticks * kBehindDrifts, kBehindUnsure);
    const Seen now = seen(trail, p, s.behind);
    bool good = fits(now, size, p, true);
    if (good && !learn(s, now)) {
        s.unsure_at += kStray;
        good = false;
    }
    if (!good) {
        if (++s.strays < kStrays) return true;
        s = Stand();
        return false;
    }
    s.strays = 0;
    ++s.packets;
    const float share = now.still ? kExactly : std::max(1.0f / static_cast<float>(s.packets), p.walks ? kWalking : kStanding);
    s.at.x += (now.at.x - s.at.x) * share;
    s.at.z += (now.at.z - s.at.z) * share;
    s.at.y = std::clamp(s.at.y, size.low.y - kBeside, size.high.y + kBeside);
    s.turned = std::remainder(s.turned + std::remainder(p.heading - now.heading - s.turned, kRound) * std::max(share, kWalking), kRound);
    return true;
}

void tell(Stand& s, std::vector<Carrier>& near_it, const Packet& p) {
    if (s.told) s = Stand();
    if (s.on >= 0) {
        const auto held = std::find_if(near_it.begin(), near_it.end(), [&](const Carrier& c) { return c.id == s.on; });
        if (held == near_it.end()) s = Stand();
        else if (tell(s, held->id, *held->trail, held->size, p, held->top)) return;
    }
    const auto away = [&](const Carrier& c) {
        const Vec3 d = minus(p.place, c.trail->before(static_cast<float>((*c.trail)[0].time - p.time) + kUsuallyBehind).position);
        return dot(d, d);
    };
    std::sort(near_it.begin(), near_it.end(), [&](const Carrier& a, const Carrier& b) { return away(a) < away(b); });
    for (const Carrier& c : near_it) {
        if (tell(s, c.id, *c.trail, c.size, p, c.top) || s.maybe == c.id) return;
    }
}

void told(Stand& s, int id, const Pose& then, const Vec3& at, const Packet& p) {
    if (s.on != id || !s.told) s = Stand();
    // How fast it walks there comes from its places: the packet's speed is that in the world.
    const float ticks = static_cast<float>(p.time - s.last);
    if (!s.packets || !p.walks || ticks > kLately) {
        s.goes = {};
    } else if (ticks > 0.5f) {
        const Vec3 d = minus(at, s.at);
        const float fast = std::hypot(d.x, d.y) / ticks, share = fast > kLegs ? kLegs / fast : 1.0f;
        s.goes = between(s.goes, {d.x / ticks * share, d.y / ticks * share, 0}, kNewPace);
    }
    s.on = id;
    s.told = true;
    s.at = at;
    s.turned = std::remainder(p.heading - heading_of(then.rotation), kRound);
    s.last = p.time;
    ++s.packets;
}

Own::Do Own::step(const Frame& f) {
    if (f.under && f.under != on_) {
        clear();
        on_ = f.under;
    } else {
        if (!on_) return Do::nothing;
        if (!f.under && (f.elsewhere || f.ms - touched_ >= kKeptMs)) {
            clear();
            return Do::nothing;
        }
        landed_ = !f.moves && (landed_ || (f.under && f.stands));
    }
    if (f.under) touched_ = f.ms;
    return landed_ ? Do::put : Do::note;
}

Place place(Stand& s, const Pose& now, const Vec3& speed, const Vec3& turn, const Vec3& here, float ticks) {
    ticks = std::clamp(ticks, 0.0f, 5.0f);
    if (!s.shows) {
        s.shown = into(now, here);
        s.shown_turned = s.turned;
        if (length(minus(s.shown, s.at)) > kGlides) s.shown = s.at;
        s.shows = true;
    }
    const float share = 1 - std::pow(kSettles, ticks), on = static_cast<float>(std::clamp(now.time - s.last, 0.0, static_cast<double>(kGoesOn))) + kTrails;
    s.shown = between(s.shown, {s.at.x + s.goes.x * on, s.at.y + s.goes.y * on, s.at.z}, share);
    s.shown_turned = std::remainder(s.shown_turned + std::remainder(s.turned - s.shown_turned, kRound) * share, kRound);
    Place out;
    out.position = out_of(now, s.shown);
    const Vec3 r = minus(out.position, now.position);
    out.speed = {speed.x + turn.y * r.z - turn.z * r.y, speed.y + turn.z * r.x - turn.x * r.z,
                 speed.z + turn.x * r.y - turn.y * r.x};
    out.heading = std::remainder(heading_of(now.rotation) + s.shown_turned, kRound);
    return out;
}

}  // namespace sampde::aboard
