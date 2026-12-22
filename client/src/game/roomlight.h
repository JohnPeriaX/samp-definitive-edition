#pragma once

#include <cstdint>

// The light in a server's interior. The game's own rooms have theirs baked into them. For a room without one it has the
// level "InteriorLighting", and that is black: a sky light of a kind this game is built without, and a weak sun the
// room's roof keeps out. It is made the light a room has in SA-MP, the same everywhere, with a little more from above.
// A place under the open sky keeps the sky.
namespace sampde::roomlight {

void install();
void shown(uintptr_t level);  // a level (ULevel*) of the map that is to be seen from now on
// Every frame. visit: the player's stay in a server's interior, another number each time, 0 = in none; map: the
// object that streams the game's map.
void update(int visit, uintptr_t map);

}  // namespace sampde::roomlight
