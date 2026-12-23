#pragma once

#include <cstdint>

// The game's map as Unreal streams it: the outside round the camera, or the rooms of the interior it is in. An interior
// of a server's lies where the game has no room: it took such a place for the outside, showed what is there (nothing,
// under the sky's light), forgot the town the player came from and loaded it again on the way out.
namespace sampde::worldmap {

void install();  // before the game's first world
void update();   // every frame

struct Interior {
    uintptr_t map = 0;  // the object that streams the map; 0: the player is outside, or in no session
    int32_t number = 0;
    bool sea = false;  // the sea is seen from there
};
Interior interior();  // the one the map is shown for

// Behind the curtain: what the view needs is loaded before all else, for longer in each frame, and the far parts of the
// town are there at once. They dissolve into view for one to four seconds otherwise, after every change of place.
void hurry(bool on);

// The last time the map was streamed.
struct Round {
    unsigned number = 0;
    int32_t area = 0;    // the interior it was for
    float at[3] = {};    // the view, metres
    int coming = 0;      // parts near the view still on their way; counted in haste only
    bool room = true;    // the game's room round the view is there, or the light of a server's; looked at in haste only
};
const Round& last_round();

void on_jump(void (*fn)());  // called before the first frame that shows the map from a place far from the last one

}  // namespace sampde::worldmap
