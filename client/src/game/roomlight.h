#pragma once

#include <cstdint>

// The light in a server's interior. For a room without one the game has the level "InteriorLighting", and that is black:
// a sky light of a kind this game is built without, and a weak sun the room's roof keeps out. It is made the light a
// room has in SA-MP, the same everywhere, with a little more from above. A place under the open sky keeps the sky.
// The game's own rooms have theirs baked into them, a third as bright as SA's and black in the corners, the player in
// them a shadow (2026-12-23). They get some of the same light on top.
namespace sampde::roomlight {

void install();
bool there(uintptr_t map);    // the light of a server's interior is to be seen, or this one has the sky
void shown(uintptr_t level);  // a level (ULevel*) of the map that is to be seen from now on
// Every frame. visit: the player's stay in a server's interior, another number each time, 0 = in none; lit: it is in a
// room of the game's that has light of its own; map: the object that streams the game's map.
void update(int visit, bool lit, uintptr_t map);

}  // namespace sampde::roomlight
