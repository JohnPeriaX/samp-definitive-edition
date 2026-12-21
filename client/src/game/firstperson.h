#pragma once

// In a sniper's scope, the camera's view and the other weapons aimed through one's own eyes this game leaves the player's
// body where it is and marks its parts, and those of the weapons in its hands, "not seen by their owner" (0x1258570). Who
// looks is the player's controller, and nobody makes it the owner of the player's body: the scope showed the player its
// own shoulder.
namespace sampde::firstperson {

// Every frame among the scripts: the body and the weapons belong to who looks. Game thread only.
void update();

}  // namespace sampde::firstperson
