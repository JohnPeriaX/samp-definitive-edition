#pragma once

#include "game/rotation.h"

// How a vehicle that somebody else drives follows the packets of its driver. Between two packets the game's
// own physics drives it with the keys of that player; a packet gives it the synced speed plus a part of the
// position error, and the rotation turns to the synced one a little every frame.
namespace sampde::follow {

struct Motion {
    ped::Vec3 position;
    rot::Quat rotation;
    ped::Vec3 speed;  // game units per tick (1/50 s)
};

struct Packet {
    Motion motion;
    float age = 0;       // ticks since it came
    bool fresh = false;  // not used yet
    bool first = false;  // of this driver: the vehicle may be anywhere
};

struct Correction {
    bool place = false;  // put it at `position`
    ped::Vec3 position;
    bool push = false;  // give it `speed`
    ped::Vec3 speed;
    rot::Quat rotation;  // every frame
};

// The same without any ground under it (the collision there is not loaded): nothing holds the vehicle up and
// the wheels do not drive it, so the packets alone move it, in every frame.
Correction glide(const Motion& now, const Packet& packet, float ticks);

// ticks: the frame time. floats: boats and aircraft move up and down more than the suspension of a car does.
Correction correct(const Motion& now, const Packet& packet, float ticks, bool floats);

}  // namespace sampde::follow
