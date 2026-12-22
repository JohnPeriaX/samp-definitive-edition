#pragma once

#include <cstdint>

// The shapes things collide with. This game has all of the original's, and an archive "vgd-overrides" of 187 that
// replace some. Most are land, roads and buildings, which fit its own map. A few are furniture and props that servers
// put into their rooms: a desk grew a top over its whole length, and the people a server stands behind it stood on it.
namespace sampde::shapes {

bool install();

int keep_originals(uintptr_t archive);  // the archive object; -> how many of the replacements it holds no more

}  // namespace sampde::shapes
