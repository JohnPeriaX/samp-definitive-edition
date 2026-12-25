#pragma once

// Two bodies that touch: people, vehicles, objects. For the speed they have in common this game takes the second one's
// times the length of the frame, the original its speed. The same at 50 frames a second, at 250 a fifth of it. Whoever
// jumped onto a player who runs was thrown off, further with every frame of touching, and two cars side by side at one
// speed pushed each other away.
namespace sampde::contact {

bool install();

}  // namespace sampde::contact
