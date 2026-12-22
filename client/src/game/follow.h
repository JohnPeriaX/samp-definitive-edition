#pragma once

#include "game/rotation.h"

// How a vehicle that somebody else drives follows the packets of its driver. Between two packets the game's
// own physics drives it with the keys of that player; a packet gives it the synced speed plus a part of the
// position error, and the rotation turns to the synced one a little every frame. This is samp.dll's way. What
// it does badly glides instead: aircraft, which its physics lets sink and jump back, and everybody far away,
// whose packets a server sends once or twice a second.
namespace sampde::follow {

constexpr double kTickUs = 20000;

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

// The way of one driver, from the packets: the last two of them and how regularly they come.
struct Track {
    Motion last, before;
    float between = 0;  // ticks of the driver's own time between these two, 0 = not known
    float every = 5;    // ticks between two packets, on average
    double came = 0;    // when the last one came,
    double due = 0;     // and when it would have without the network's ups and downs
    bool any = false;
};
void add(Track& track, const Motion& motion, double now);  // now in ticks

// What glide() moved it with last: the game's physics adds gravity and drag to that, which are not the driver's.
struct Glider {
    ped::Vec3 speed, turn;            // per tick; the turn in radians about the world's axes
    ped::Vec3 way_speed, way_turn;    // those of the driver's curve then
    double packet = 0;                // which came at this time
    bool on = false;
};

struct Correction {
    bool place = false;  // put it at `position`
    ped::Vec3 position;
    bool push = false;  // give it `speed`
    ped::Vec3 speed;
    rot::Quat rotation;  // every frame
};

// The packets alone move it, in every frame: along the curve the driver flew last, and from where it is into that curve
// without a jolt. Also right without any ground under it (the collision there is not loaded), where nothing holds the
// vehicle up and the wheels do not drive it. first: put it there.
Correction glide(const Motion& now, const Track& track, bool first, double time, float ticks, Glider& glider);

// aircraft: see above.
bool glides(bool aircraft, bool ground, const Track& track);

// ticks: the frame time. floats: boats and aircraft move up and down more than the suspension of a car does.
Correction correct(const Motion& now, const Packet& packet, float ticks, bool floats);

}  // namespace sampde::follow
