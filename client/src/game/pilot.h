#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

// How a helicopter is flown: the game's four inputs of it, and what SA-MP's packets say of them. With a keyboard this
// game has keys of its own (the mouse buttons for up and down, the pedals to tip it, the mouse or the arrow keys to turn
// it); in San Andreas, and so for everybody who sees it, the pedals are up and down, the stick tips it and the keys to
// look aside turn it. The game's own settings cannot give those keys back, as it tips by the pedals of the cars: who
// wants them chooses them in F3.
namespace sampde::pilot {

struct Stick {
    float yaw = 0, pitch = 0, roll = 0, lift = 0;  // -1..1; 1 = to the right, nose up, over to the left, up
};

struct Told {
    int16_t left_right = 0, up_down = 0;  // -128..128; 128 = right and nose up
    bool up = false, down = false, turns_left = false, turns_right = false;
};

inline Told told(const Stick& s) {
    const auto stick = [](float v) { return static_cast<int16_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 128.0f)); };
    // The mouse turns it by a little all the time: those are no keys.
    return {stick(-s.roll), stick(s.pitch), s.lift > 0.0f, s.lift < 0.0f, s.yaw <= -0.99f, s.yaw >= 0.99f};
}

inline Stick flown(const Told& t) {
    const auto pair = [](bool more, bool less) { return (more ? 1.0f : 0.0f) - (less ? 1.0f : 0.0f); };
    return {pair(t.turns_right, t.turns_left), t.up_down / 128.0f, -t.left_right / 128.0f, pair(t.up, t.down)};
}

// The keys that tip it. Both at once: neither.
inline Stick tipped(Stick s, bool nose_down, bool nose_up) {
    if (nose_down != nose_up) s.pitch = nose_down ? -1.0f : 1.0f;
    return s;
}

// San Andreas steers everything else with the arrow keys as well: to the side as with the keys to steer, up and down tip a
// car in the air and lean a bike. This game has no key that tips a car. arrow: -128..128, as its stick; game: what this game
// has for the same, more than that where its own keys lean a bike.
inline int16_t with_arrow(int32_t game, int32_t arrow) {
    const int32_t own = static_cast<int16_t>(game);
    return static_cast<int16_t>(arrow == 0 ? own : std::clamp(own + arrow, -128, 128));
}

struct Keys {
    bool gas = false, brake = false, look_left = false, look_right = false;
    bool left = false, right = false, nose_down = false, nose_up = false;  // the arrow keys
};

// San Andreas's keys (0x6c4830). The keys to steer roll it over in both, so that is what the game has made of them.
// levels: the horn is held, and the game brings it upright.
inline Stick as_in_sa(const Stick& game, const Keys& keys, bool levels) {
    const auto pair = [](bool more, bool less) { return (more ? 1.0f : 0.0f) - (less ? 1.0f : 0.0f); };
    if (levels) return {0, game.pitch, game.roll, pair(keys.gas, keys.brake)};
    return {pair(keys.look_right, keys.look_left), pair(keys.nose_up, keys.nose_down), keys.left != keys.right ? pair(keys.left, keys.right) : game.roll,
            pair(keys.gas, keys.brake)};
}

}  // namespace sampde::pilot
