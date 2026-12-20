#pragma once

// Parts of the story game that have no place on a server.
namespace sampde::singleplayer {

// No random people, traffic, parked cars, trains and planes: everything in the world comes from the server.
void remove();

// SetPlayerWantedLevel. As in SA-MP the stars are only a picture: the police of the story is never after us.
void show_stars(int level);

}  // namespace sampde::singleplayer
