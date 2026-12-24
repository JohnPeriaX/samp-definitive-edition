#pragma once

#include <cstdint>

#include "net/animations.h"

// What samp.dll 0.3.7-R1 makes of the animations and special actions of players. No game code in here.
namespace sampde::acting {

// SPECIAL_ACTION_*
enum : uint8_t {
    kActionNone = 0,
    kActionDuck = 1,
    kActionJetpack = 2,
    kActionGettingIn = 3,
    kActionGettingOut = 4,
    kActionDance1 = 5,
    kActionDance4 = 8,
    kActionHandsUp = 10,
    kActionPhone = 11,
    kActionPhoneAway = 13,
    kActionBeer = 20,
    kActionCigarette = 21,
    kActionWine = 22,
    kActionSprunk = 23,
    kActionCuffed = 24,
    kActionCarrying = 25,
    kActionPiss = 68,
};

// A drink or a cigarette in the hand: it goes to the mouth, and the head stays with it.
constexpr bool holds_to_mouth(int action) { return action >= kActionBeer && action <= kActionSprunk; }

// Whether another player's packets start or end an animation on its ped (0x12ef0).
class Animations {
public:
    enum class Do { kNothing, kPlay, kEat, kStop };

    // The server plays one on it (ApplyAnimation): it goes on until the player's packets have another number.
    void ordered() { ordered_ = true; }

    // Every packet on foot. named_runs: an animation played by its name goes on. kEat: the player has got something out
    // of a vending machine and goes on with eating it, which no packet says.
    Do told(uint16_t id, uint16_t flags, bool named_runs) {
        const uint32_t now = flags & net::animations::kByTheGame ? 0 : id | uint32_t{flags} << 16;
        if (now != last_) {
            const bool vending = last_ == kVending;
            last_ = now;
            ordered_ = false;
            if (now) return Do::kPlay;
            return vending ? Do::kEat : Do::kNothing;
        }
        return !now && !ordered_ && named_runs ? Do::kStop : Do::kNothing;
    }

private:
    static constexpr uint32_t kVending = 0x1804067c;  // VENDING:VEND_USE
    uint32_t last_ = 0;
    bool ordered_ = false;
};

// What our own player does, as far as it is a special action.
struct Doing {
    uint8_t dance = 0;  // kActionDance1..4
    uint8_t thing = 0;  // kActionBeer..kActionSprunk
    bool phone = false, piss = false, cuffed = false, carrying = false;
    bool jetpack = false, hands_up = false;  // the game's own tasks run
    bool ducking = false, getting_in = false, getting_out = false;
};

inline uint8_t action_of(const Doing& d) {  // 0x3340
    if (d.jetpack) return kActionJetpack;
    if (d.dance) return d.dance;
    if (d.hands_up) return kActionHandsUp;
    if (d.phone) return kActionPhone;
    if (d.piss) return kActionPiss;
    if (d.ducking) return kActionDuck;
    if (d.getting_in) return kActionGettingIn;
    if (d.getting_out) return kActionGettingOut;
    if (d.thing) return d.thing;
    if (d.cuffed) return kActionCuffed;
    if (d.carrying) return kActionCarrying;
    return kActionNone;
}

// Numbers an anticheat takes for a cheat when a player on foot has them: riding a bicycle or sitting in a car, and
// CJ's run in another skin. The game can keep the first two for a moment after getting out.
inline bool looks_like_cheating(int id, bool as_cj) {
    constexpr int kRunPlayer = 1231, kSprintCivi = 1246;
    return (id >= 156 && id <= 162) || (id >= 1055 && id <= 1059) || (!as_cj && (id == kRunPlayer || id == kSprintCivi));
}

// What a player holds and how it lies in the right hand (0xaaba0): metres along the bone's axes.
struct Thing {
    int model = 0;
    float x = 0, y = 0, z = 0;
};
inline const Thing* thing_of(uint8_t action) {
    static constexpr Thing kThings[] = {
        {1543, 0.05f, 0.03f, -0.3f}, {1485, 0, 0, 0}, {1486, 0.05f, 0.03f, -0.05f}, {1546, 0.04f, 0.1f, -0.02f}};
    return action >= kActionBeer && action <= kActionSprunk ? &kThings[action - kActionBeer] : nullptr;
}

}  // namespace sampde::acting
