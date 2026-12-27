#pragma once

#include <cstdint>
#include <string>

// The parachute (weapon 46). This game's own script opens and steers our player's, as in SA-MP: client/scm/build_scm.py
// starts it. Here is what one sees of it on everybody else: the pack on the back, and the open canopy by the rules of
// samp.dll 0.3.7-R3. Game thread only.
namespace sampde::parachute {

bool install();

// What the canopy plays while its player plays an animation of the file PARACHUTE.
struct Part {
    const char* player;
    const char* canopy;  // null: it goes on with the one it opens with
    bool loops;
};
const Part* part_of(const std::string& animation);  // null: nothing, a free fall for one

// Over one other player. Its functions run commands of the scripts.
struct Canopy {
    int32_t object = -1;
    bool open = false;
    const Part* next = nullptr;  // waits for the pack on the back and the canopy's files
    uint64_t asked = 0;
};
void update(Canopy& c, int32_t ped);  // every frame
void take_away(Canopy& c);            // at once: the player gets into a vehicle, or is gone

}  // namespace sampde::parachute
