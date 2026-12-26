#pragma once

// Sounds without a place in the world get quieter by the game's own rule when what makes them is far away. This game leaves
// that to Unreal, which does it only for sounds that have a place: two of an explosion have none, and they were heard at
// full volume over the whole map. The same with the shots near the camera and the ambience of three zones.
namespace sampde::farsounds {

bool install();

}  // namespace sampde::farsounds
