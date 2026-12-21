#pragma once

// This game grows grass on the lawns of its map. The lawns come with the map and know nothing of a server: without
// this the grass stands in the air where the server took the ground away, and grows through what it laid there. A tuft
// is left out where its ground is gone or something of the server lies on it. Game thread only.
namespace sampde::grass {

void install();  // the hooks

// Looks at what the server has taken away and put down since the last time. Every frame while the scripts run, after
// the buildings and the objects.
void update();

}  // namespace sampde::grass
