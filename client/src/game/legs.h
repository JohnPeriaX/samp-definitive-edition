#pragma once

#include <algorithm>

// How a player sprints, on foot, in the water and on a bicycle. In San Andreas (CPlayerPed::ControlButtonSprint,
// 0x60A610) every tap of the key adds to the effort. A key that is held keeps it at 1, the plain sprint, or on a bicycle
// just pedalling; from 5 on, so by tapping only, one gets faster, and out of breath in the end. This game has dropped the
// taps: a bicycle gets the extra push for as long as the key is held, and nobody tires of it.
namespace sampde::legs {

constexpr float kTap = 4, kHeld = 0.7f, kFree = 0.2f;  // the game's own table still has them all, 0x5032170
constexpr float kPlain = 1, kHard = 5, kMost = 10;
constexpr float kPedals = 4.9f, kTires = 0.4f;  // what pedalling is on a bicycle, and how it ends when one is tired
constexpr float kTapping = 8;                   // another player who taps, see Key::tapping
constexpr double kTapsFor = 900;

struct Key {
    bool held = false;
    double last = -1e12, before = -1e12;  // the last two taps, ms

    bool tapped(bool now, double time) {
        const bool tap = now && !held;
        held = now;
        if (tap) {
            before = last;
            last = time;
        }
        return tap;
    }
    // Packets show the key ten times a second, so of another player's taps only some: two of them soon after each other
    // are a player who goes on tapping.
    bool tapping(double time) const { return time - before < kTapsFor; }
};

// The key has just gone down: what the game's function is to be given, it takes off what a held key loses first.
// False: too much out of breath for the tap to count.
inline bool tap(float& effort, float energy, float ticks) {
    if (effort <= 0 && energy <= 0) return false;
    effort = std::min(effort + kTap, kMost) + kHeld * ticks;
    return true;
}

// All of it for another player, who does not tire here: its owner does.
inline float next(float effort, bool held, bool tap, bool tapping, float ticks) {
    if (tap) effort = std::min(effort + kTap, kMost);
    else if (held) effort = std::max(effort - kHeld * ticks, kPlain);
    else effort = std::max(effort - kFree * ticks, 0.0f);
    return tapping ? std::max(effort, kTapping) : effort;
}

// 0: no sprint, 1: the plain one, else so much faster.
inline float pace(float effort, float bonus) {
    if (effort <= 0) return 0;
    return 1 + std::max(effort / kHard - 1, 0.0f) * bonus;
}

}  // namespace sampde::legs
