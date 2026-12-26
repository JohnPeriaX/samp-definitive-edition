#pragma once

#include <cstdint>

#include "game/ped.h"

// Questions about the game world as a whole. Game thread only.
namespace sampde::world {

struct ScreenPoint {
    float x = 0, y = 0;  // pixels of the game window
    float depth = 0;     // metres in front of the camera
};

bool to_screen(const ped::Vec3& p, ScreenPoint& out);  // false: behind the camera
ped::Vec3 camera();
bool direction(float x, float y, ped::Vec3& way);  // from the camera through that pixel, one metre long
uintptr_t object_on(const ped::Vec3& from, const ped::Vec3& to);  // the first CObject* on the way, 0 = none
bool in_sight(const ped::Vec3& from, const ped::Vec3& to);  // no building or object between

uint32_t frame();    // counts the game's frames
uint32_t time_ms();  // the game clock, stands still while the game is paused

}  // namespace sampde::world
