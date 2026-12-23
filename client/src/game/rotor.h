#pragma once

#include <algorithm>

#include "game/offsets.h"

// A helicopter's rotor. The game spins it and gives it lift as soon as somebody sits at the controls, engine or not.
// samp.dll (0x9e5a2, 0x9e826) has one with its engine off run as a vehicle nobody drives: the rotor runs down, there is
// no lift, and its sound, which goes by the rotor alone, fades with it.
namespace sampde::rotor {

// The status (kEntityStatus >> 3) the game's code is to find while it runs for a helicopter with somebody in it.
inline int status(int now, bool engine_on) {
    if (now == off::kStatusWrecked) return now;
    return engine_on ? now : off::kStatusAbandoned;
}

// Its speed after a turn of the game's code. That adds the same bit each frame, however long the frame took: here as
// much as in a fiftieth of a second at the 50 frames SA-MP runs at by default. It slows down by the time already.
inline float speed(float before, float after, float step) {
    if (after <= before) return after;
    return before + (after - before) * std::clamp(step, 0.0f, 3.0f);
}

// The sounds of a helicopter without our own player at the controls. The game goes on with them only while the place of
// the player's own engine holds this helicopter's; else it leaves them as they are. Those of another player's flight
// were heard for good then, the rotor standing: SA and SA-MP have that as well. Here they follow the rotor down, as
// while somebody flies it, and end with it.
enum class Sound { TheGames, ByRotor, End };
constexpr float kHeard = 0.15f * 0.22f;  // slower than that the rotor has no sound, by the game's own curve (0x5030280)

inline Sound sound(bool wrecked, bool holds_its_engine, float speed, bool any) {
    if (wrecked || holds_its_engine) return Sound::TheGames;
    if (speed > kHeard) return Sound::ByRotor;
    return any ? Sound::End : Sound::TheGames;
}

}  // namespace sampde::rotor
