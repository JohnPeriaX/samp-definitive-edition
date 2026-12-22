#pragma once

// The outside is not seen from another interior. SA draws nothing of interior 0 there. This game hides its sky and its
// far land and leaves the quarters it has loaded in view, which its own rooms cover with their walls: from a server's
// room the town shows through every thin floor. Here the picture is made without them; they stay loaded and where they
// are, so on the way out they are there at once.
namespace sampde::outside {

void install();

}  // namespace sampde::outside
