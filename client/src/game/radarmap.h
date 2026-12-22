#pragma once

#include <cstdint>

// How this game's own radar and the map of its menu draw the blips.
namespace sampde::radarmap {

// 0xRRGGBBAA, colour 1004 of samp.dll's radar table: an empty vehicle near the player, a small faint square.
constexpr uint32_t kScannedColour = 0x89A4C440;

bool install();  // false: a part of it does not fit this version of the game

}  // namespace sampde::radarmap
