#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "game/ped.h"

// Players are solid for each other, as in SA-MP: one in the way is walked around, one in a doorway blocks it. But the
// others stand where their owners' computers have them, whatever is there here, and each pulled back to that place they
// can hold a player between them for good. So:
//  - Two others never push each other: their places come from the server.
//  - The local player squeezes out where others leave it no way at all: slowly, past them, never through the middle of
//    one, and those behind it are solid again. The same where it was put into one (a spawn): it can only get out of
//    that one, not across it.
// Nor do they have to stay near each other, as the game's own two players do.
// Nothing of it is sent: the server gets the player's own place as before. Game thread only.
namespace sampde::crowd {

struct Body {
    uintptr_t ped = 0;
    ped::Vec3 at;
};

// Whom the local player does not touch now, and where it may go among them.
class Passing {
public:
    // on_foot: it is on foot. wish: the way along the ground the player holds, of length 1; nothing held: 0 0.
    void update(uint64_t now_ms, const ped::Vec3& me, bool on_foot, const ped::Vec3& wish, const std::vector<Body>& others);
    bool holds(uintptr_t ped) const;
    size_t count() const { return near_.size(); }
    bool held_in() const { return held_in_; }  // others leave it no way out
    // What it goes in `seconds` instead of `step`, both along the ground in metres: into the middle of nobody.
    ped::Vec3 step(const ped::Vec3& me, const ped::Vec3& step, float seconds) const;

private:
    static constexpr int kWays = 16;
    bool no_way_out(const ped::Vec3& me, const std::vector<Body>& others) const;

    struct Near {
        uintptr_t ped;
        ped::Vec3 at;
        float least;    // metres from middle to middle: the player gets no nearer
        float outward;  // where it is nearer: so much of every step has to lead away
    };
    std::vector<Near> near_;
    std::array<float, kWays> vain_{};  // seconds of pushing into each direction that led nowhere
    ped::Vec3 from_, was_;             // the player has not got away from the one, and was at the other a frame ago
    ped::Vec3 held_at_;
    float core_ = 0;                   // how near to the middle of the others it gets out
    float pushed_ = 0;                 // seconds of pushing since
    float squeezed_ = 0;
    bool held_in_ = false;
    uint64_t last_ms_ = 0, wished_ms_ = 0;
};

bool install();
void update(bool in_world);        // every frame among the scripts, after the players
void after_control(uintptr_t me);  // the game has worked out how fast the local player goes, but not moved it yet

}  // namespace sampde::crowd
