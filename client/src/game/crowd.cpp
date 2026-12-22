#include "game/crowd.h"

#include <windows.h>

#include <algorithm>
#include <cmath>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/remote.h"
#include "hooks.h"
#include "log.h"

namespace sampde::crowd {
namespace {

using mem::field;

// Two peds touch at 0.7 m from middle to middle.
constexpr float kInside = 0.45f;    // so near only one who was put into another
constexpr float kAround = 1.2f;     // who may be holding the player
constexpr float kTouch = 0.85f;     // the next one on the way through
constexpr float kApart = 0.8f;
constexpr float kSameLevel = 1.4f;  // metres up or down; more: one stands on the other's shoulders
constexpr uint64_t kApartMs = 400;
constexpr float kGotOn = 0.15f;     // metres in...
constexpr uint64_t kStuckMs = 300;  // ...this time: less with a direction held, and the player is stuck

float flat(const ped::Vec3& a, const ped::Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
bool same_level(const ped::Vec3& a, const ped::Vec3& b) { return std::fabs(a.z - b.z) < kSameLevel; }

}  // namespace

void Passing::update(uint64_t now, const ped::Vec3& me, bool on_foot, bool walks, const std::vector<Body>& others) {
    if (!on_foot) {
        through_.clear();
        walks = false;
    }
    if (!walks || flat(me, from_) >= kGotOn) {
        from_ = me;
        from_ms_ = now;
    }
    const bool stuck = now - from_ms_ >= kStuckMs;
    const float reach = stuck ? kAround : walks && !through_.empty() ? kTouch : kInside;
    for (const Body& other : others) {
        if (!on_foot || !same_level(me, other.at)) continue;
        const float away = flat(me, other.at);
        const auto it = std::find_if(through_.begin(), through_.end(), [&](const Through& t) { return t.ped == other.ped; });
        if (it != through_.end()) {
            if (away < kApart) it->near_ms = now;
        } else if (away < reach) {
            through_.push_back({other.ped, now});
        }
    }
    std::erase_if(through_, [now](const Through& t) { return now - t.near_ms >= kApartMs; });
}

bool Passing::holds(uintptr_t ped) const {
    return std::any_of(through_.begin(), through_.end(), [ped](const Through& t) { return t.ped == ped; });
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

bool go_through(uintptr_t a, uintptr_t b) {
    if (!is_player(b) || !is_player(a)) return false;
    const uintptr_t me = ped::local();
    if (a == me || b == me) return g_passing.count() && g_passing.holds(a == me ? b : a);
    return same_level(ped::position(a), ped::position(b));
}

void __fastcall hk_pre_collision(uintptr_t ped, uintptr_t other, bool shift, bool* no_collision, bool* ignored, bool* fixed,
                                 bool* stuck) {
    if (go_through(ped, other)) {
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
        const ped::Vec3 p = ped::position(other);
        if (flat(at, p) < 3) around.push_back({other, p});
    }
    const remote::LocalInput input = remote::local_input();
    const size_t before = g_passing.count();
    const bool on_foot = !ped::in_vehicle(me) && !ped::dying(me);
    g_passing.update(GetTickCount64(), at, on_foot, input.left_right || input.up_down, around);
    static int told = 0;
    if (!before && g_passing.count() && told < 20 && ++told)
        SLOG("crowd: the player goes through %zu others, %zu within 3 m", g_passing.count(), around.size());
}

}  // namespace sampde::crowd
