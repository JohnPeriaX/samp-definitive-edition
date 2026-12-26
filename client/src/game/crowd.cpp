#include "game/crowd.h"

#include <windows.h>

#include <algorithm>
#include <cmath>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/remote.h"
#include "game/surfing.h"
#include "hooks.h"
#include "log.h"

namespace sampde::crowd {
namespace {

using mem::field;

// Two peds touch at 0.7 m from middle to middle.
constexpr float kTouch = 0.7f, kApart = 0.72f;
constexpr float kInside = 0.45f;    // so near only one who was put into another
constexpr float kAround = 1.2f;     // who may be holding the player
constexpr float kPassesBy = 0.66f;  // so far beside a way somebody still blocks it
constexpr float kOut = 0.75f;       // nobody nearer: it is out
constexpr float kSameLevel = 1.4f;  // metres up or down; more: one stands on the other's shoulders
constexpr float kGotOn = 0.6f;      // metres: then it is not held
constexpr float kPushes = 0.6f;     // seconds
constexpr float kInVain = 0.5f;     // seconds into one direction, slower than...
constexpr float kNowhere = 0.5f;    // ...so many metres a second: no way out there, whatever it is
constexpr uint64_t kGivesUpMs = 3000;
// Squeezing: metres a second, and how near to the middle of the others. In a thick crowd it gets nearer after a while.
constexpr float kSqueezes = 1.8f, kCore = 0.35f, kCorePerSecond = 0.08f;
// So much of a step has to lead away from one who is nearer than that all the same: a wall has pushed the player there;
// and from the one it was put into. Out of several there is no such way: it only gets no nearer to any.
constexpr float kOutward = 0.7f, kOutOfOne = 0.35f;
constexpr float kPi = 3.14159265f;

float flat(const ped::Vec3& a, const ped::Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
bool same_level(const ped::Vec3& a, const ped::Vec3& b) { return std::fabs(a.z - b.z) < kSameLevel; }

}  // namespace

// Every way is blocked, by somebody near or because the player has pushed that way and got nowhere (a wall, a car).
bool Passing::no_way_out(const ped::Vec3& me, const std::vector<Body>& others) const {
    for (int k = 0; k < kWays; ++k) {
        const float a = 2 * kPi * static_cast<float>(k) / kWays, x = std::cos(a), y = std::sin(a);
        bool blocked = false;
        for (int d = -2; d <= 2; ++d) blocked = blocked || vain_[static_cast<size_t>((k + d + kWays) % kWays)] >= kInVain;
        for (const Body& o : others) {
            const float ox = o.at.x - me.x, oy = o.at.y - me.y;
            blocked = blocked || (same_level(me, o.at) && std::hypot(ox, oy) < kAround && ox * x + oy * y > 0 &&
                                  std::fabs(ox * y - oy * x) < kPassesBy);
        }
        if (!blocked) return false;
    }
    return true;
}

void Passing::update(uint64_t now, const ped::Vec3& me, bool on_foot, const ped::Vec3& wish, const std::vector<Body>& others) {
    const float dt = last_ms_ && now > last_ms_ ? std::min(static_cast<float>(now - last_ms_) / 1000.0f, 0.1f) : 0.0f;
    if (!on_foot) *this = {};
    last_ms_ = now;
    const bool walks = on_foot && (wish.x != 0 || wish.y != 0);
    if (flat(me, from_) >= kGotOn) {
        from_ = me;
        vain_ = {};
        pushed_ = 0;
    }
    if (walks && dt > 0) {
        const int way = static_cast<int>(std::lround(std::atan2(wish.y, wish.x) * kWays / (2 * kPi)));
        float& vain = vain_[static_cast<size_t>((way + kWays) % kWays)];
        const float goes = ((me.x - was_.x) * wish.x + (me.y - was_.y) * wish.y) / dt;
        vain = goes < kNowhere ? vain + dt : 0.0f;
        pushed_ += dt;
        if (held_in_) squeezed_ += dt;
        wished_ms_ = now;
    }
    was_ = me;
    const auto somebody = [&](float within) {
        return std::any_of(others.begin(), others.end(),
                           [&](const Body& o) { return same_level(me, o.at) && flat(me, o.at) < within; });
    };
    if (!held_in_ && walks && pushed_ >= kPushes && somebody(kAround) && no_way_out(me, others)) {
        held_in_ = true;
        held_at_ = me;
        squeezed_ = 0;
        core_ = kCore;  // but whom it stands in already does not stop it
        for (const Body& o : others)
            if (same_level(me, o.at)) core_ = std::min(core_, flat(me, o.at));
    } else if (held_in_ && (now - wished_ms_ >= kGivesUpMs || !somebody(flat(me, held_at_) < kGotOn ? kAround : kOut))) {
        held_in_ = false;
        vain_ = {};
        pushed_ = 0;
    }
    const float core = std::clamp(core_ - (squeezed_ - 1.0f) * kCorePerSecond, 0.0f, core_);
    std::vector<Near> near_now;
    for (const Body& o : others) {
        if (!on_foot || !same_level(me, o.at)) continue;
        const float away = flat(me, o.at);
        if (away < kInside || (holds(o.ped) && away < kApart) || (held_in_ && away < kAround))
            near_now.push_back({o.ped, o.at, held_in_ ? core : kTouch, held_in_ ? kOutward : kOutOfOne});
    }
    if (!held_in_ && near_now.size() > 1)
        for (Near& n : near_now) n.outward = 0;
    near_ = std::move(near_now);
}

ped::Vec3 Passing::step(const ped::Vec3& me, const ped::Vec3& step, float seconds) const {
    float length = std::hypot(step.x, step.y);
    if (near_.empty() || length < 1e-5f) return step;
    if (held_in_) length = std::min(length, kSqueezes * seconds);
    // The free way nearest to the one it would go.
    const float ahead = std::atan2(step.y, step.x);
    for (int k = 0; k <= 20; ++k) {
        const float a = ahead + kPi / 18 * static_cast<float>(k % 2 ? (k + 1) / 2 : -k / 2);
        const ped::Vec3 to = {me.x + std::cos(a) * length, me.y + std::sin(a) * length, me.z};
        if (std::all_of(near_.begin(), near_.end(), [&](const Near& n) {
                return flat(to, n.at) >= std::min(n.least, flat(me, n.at) + n.outward * length) - 1e-4f;
            }))
            return {to.x - me.x, to.y - me.y, step.z};
    }
    return {0, 0, step.z};
}

bool Passing::holds(uintptr_t ped) const {
    return std::any_of(near_.begin(), near_.end(), [ped](const Near& n) { return n.ped == ped; });
}

namespace {

// CPed::SpecialEntityPreCollisionStuff. The game asks it for every ped and thing near enough to touch, for both of two
// peds, when it moves the ped and when it pushes it out of another; with *no_collision set it goes on to the next.
using PreCollision = void(__fastcall*)(uintptr_t ped, uintptr_t other, bool shift, bool* no_collision, bool* ignored,
                                       bool* fixed, bool* stuck);
PreCollision o_pre_collision = nullptr;

Passing g_passing;

bool is_player(uintptr_t entity) {
    return (field<uint8_t>(entity, off::kEntityStatus) & 7) == off::kEntityIsPed && field<uint32_t>(entity, off::kPedType) <= 1;
}

// Where the player wants to walk: the direction held, seen from the camera.
ped::Vec3 wish() {
    const remote::LocalInput input = remote::local_input();
    if (input.off || (!input.left_right && !input.up_down)) return {};
    const uintptr_t cam = std::min<uint8_t>(mem::at<uint8_t>(off::kCameraActiveCam), 2) * off::kCamSize;
    const ped::Vec3 front = mem::at<ped::Vec3>(off::kCamFront + cam);
    const float on = -static_cast<float>(input.up_down), right = static_cast<float>(input.left_right);
    const float x = front.x * on + front.y * right, y = front.y * on - front.x * right, length = std::hypot(x, y);
    return length > 1e-3f ? ped::Vec3{x / length, y / length, 0} : ped::Vec3{};
}

bool go_through(uintptr_t a, uintptr_t b) {
    if (!is_player(b) || !is_player(a)) return false;
    const uintptr_t me = ped::local();
    if (a == me || b == me) return g_passing.count() && g_passing.holds(a == me ? b : a);
    return same_level(ped::position(a), ped::position(b));
}

// Another player who goes with something meets nobody, only the local player if that stands on the same thing.
bool goes_by(uintptr_t a, uintptr_t b) {
    const int first = remote::carried(a), second = remote::carried(b);
    if (!first && !second) return false;
    const uintptr_t me = ped::local();
    return !surfing::on() || !((a == me && second == surfing::on()) || (b == me && first == surfing::on()));
}

void __fastcall hk_pre_collision(uintptr_t ped, uintptr_t other, bool shift, bool* no_collision, bool* ignored, bool* fixed,
                                 bool* stuck) {
    if (goes_by(ped, other) || go_through(ped, other)) {
        *no_collision = true;
        return;
    }
    o_pre_collision(ped, other, shift, no_collision, ignored, fixed, stuck);
}

}  // namespace

bool install() {
    // Another player's ped is the second player while the game's own code moves it (remote.cpp). One further than 20 m
    // away was not let walk on: it slid along with still legs.
    constexpr uint8_t kYes[] = {0xB0, 0x01, 0xC3};  // mov al, 1; ret
    const bool apart = hooks::patch("two players far apart", &mem::at<uint8_t>(off::kFnMayWalkAway),
                                    off::kSigMayWalkAway, kYes, sizeof(kYes));
    return hooks::attach("CPed::SpecialEntityPreCollisionStuff", &mem::at<uint8_t>(off::kFnPedPreCollision),
                         off::kSigPedPreCollision, reinterpret_cast<void*>(&hk_pre_collision),
                         reinterpret_cast<void**>(&o_pre_collision)) && apart;
}

void update(bool in_world) {
    static std::vector<uintptr_t> peds;
    static std::vector<Body> around;
    around.clear();
    const uintptr_t me = ped::local();
    if (!me || !in_world) {
        g_passing = Passing();
        return;
    }
    const ped::Vec3 at = ped::position(me);
    remote::peds(peds);
    for (const uintptr_t other : peds) {
        if (goes_by(me, other)) continue;
        const ped::Vec3 p = ped::position(other);
        if (flat(at, p) < 3) around.push_back({other, p});
    }
    const bool on_foot = !ped::in_vehicle(me) && !ped::dying(me), held = g_passing.held_in();
    g_passing.update(GetTickCount64(), at, on_foot, wish(), around);
    static int told = 0;
    if (!held && g_passing.held_in() && told < 20 && ++told)
        SLOG("crowd: %zu others leave the player no way out at %.1f %.1f %.1f, it squeezes past them", g_passing.count(), at.x, at.y, at.z);
}

void after_control(uintptr_t me) {
    const float ticks = mem::at<float>(off::kTimeStep);
    if (!g_passing.count() || !(ticks > 0.01f) || ped::in_vehicle(me)) return;
    ped::Vec3 v = ped::speed(me);
    const ped::Vec3 step = g_passing.step(ped::position(me), {v.x * ticks, v.y * ticks, 0}, ticks / 50);
    v.x = step.x / ticks;
    v.y = step.y / ticks;
    ped::set_speed(me, v);
}

}  // namespace sampde::crowd
