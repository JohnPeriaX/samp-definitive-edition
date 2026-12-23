#pragma once

#include <cstdint>
#include <functional>

// The outside is not seen from another interior. SA draws nothing of interior 0 there. This game hides its sky and its
// far land and leaves the quarters it has loaded in view, which its own rooms cover with their walls: from a server's
// room the town shows through every thin floor. Here the picture is made without them; they stay loaded and where they
// are, so on the way out they are there at once.
namespace sampde::outside {

void install();

// Each part of the town in the object that streams the map (off::kQuarterParts), there or not.
void each_part(uintptr_t map, const std::function<void(uintptr_t part)>& fn);

}  // namespace sampde::outside
