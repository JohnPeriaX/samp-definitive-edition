#pragma once

#include <functional>

#include "game/rotation.h"

// How other players and the vehicles they drive follow their packets. Between two packets the game's own physics moves
// a vehicle with the keys of its driver; a packet gives it the synced speed plus a part of the position error, and the
// rotation turns to the synced one a little every frame. This is samp.dll's way. Better than that: what the network
// makes of the times of the packets is evened out, a turn goes on until the next packet, and a car on its wheels keeps
// to the ground of this game. What the physics does badly glides instead: aircraft, which it lets sink and jump back,
// and everybody far away, whose packets a server sends once or twice a second.
namespace sampde::follow {

constexpr double kTickUs = 20000;

struct Motion {
    ped::Vec3 position;
    rot::Quat rotation;
    ped::Vec3 speed;  // game units per tick (1/50 s)
};

// The way of one player, from the packets: the last two of them and how regularly they come.
struct Track {
    Motion last, before;
    float between = 0;  // ticks of the driver's own time between these two, 0 = not known
    float every = 5;    // ticks between two packets, on average
    double came = 0;    // when the last one came,
    double due = 0;     // and when it would have without the network's ups and downs
    int late = 0;       // packets in a row that came later than that; below 0: earlier
    bool any = false;
};
// now in ticks; moves: from this speed on the way tells how long the player took for it. took: it is known; kAsLong: only
// that the way does not tell it.
constexpr float kDrives = 0.1f, kWalks = 0.06f;
constexpr float kAsLong = -1;
void add(Track& track, const Motion& motion, double now, float moves = kDrives, float took = 0);

// The frame it is moved in.
struct Frame {
    double time = 0;     // ticks
    float ticks = 1;     // since the last one
    bool fresh = false;  // a packet has come since then
    bool first = false;  // the first one of this player: the vehicle may be anywhere
};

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
// vehicle up and the wheels do not drive it.
Correction glide(const Motion& now, const Track& track, const Frame& frame, Glider& glider);

// aircraft: see above.
bool glides(bool aircraft, bool ground, const Track& track);

// What there is to know about a vehicle its physics moves.
struct Body {
    bool floats = false;  // a boat or an aircraft: moves up and down more than the suspension of a car does
    bool stands = false;  // its wheels are on something solid here
    std::function<bool(const ped::Vec3& place)> solid;  // would they be with the vehicle at this place?
    std::function<bool(const ped::Vec3& place)> buried;  // or would they be in the ground?
};

// What correct() remembers of it: how it turned it last, for how many packets something has kept it away, and how much of
// the last packet's change of speed is still to come.
struct Turner {
    rot::Quat set;
    bool on = false;
    int away = 0;
    ped::Vec3 push;
};

Correction correct(const Motion& now, const Track& track, const Frame& frame, const Body& body, Turner& turner);

// Where a player on foot is by now, and how fast. stops: it has let go of the keys. falling: it is in the air, where
// nobody stops or waits.
struct Walk {
    ped::Vec3 position, speed;
    bool stale = false;  // nothing has been heard for long: it stands there
};
Walk walk(const Track& track, double time, bool stops, bool falling);

void set_gravity(float per_tick);  // the server has changed how fast things fall
float gravity();

// Where it looks in this frame, radians; now: in the last one. aims: only where the last packet says.
float face(float now, const Track& track, double time, float ticks, bool aims);

// How another player aims: where the camera looks and stands (packet 203). Ten a second come meanwhile, and taken as they
// are the gun jerks with every one of them.
struct Look {
    float heading = 0, up = 0;  // of the camera, radians
    float tilt = 0;             // how far up the body aims
    ped::Vec3 from;             // the camera's place from the player's own: to its right, to where it looks, up
};
struct Gaze {
    Look last, now;            // what the packet said, and what there is to see in this frame
    ped::Vec3 turning;         // of heading, up and tilt between the last two packets, per tick
    ped::Vec3 speed;           // of the same three in `now`
    float every = 5.5f;        // ticks between two packets, on average
    double came = 0, due = 0;  // as in Track
    bool any = false;
};
void look(Gaze& gaze, const Look& look, double now, bool begins);  // begins: until now it has not been aiming
void gaze(Gaze& gaze, double time, float ticks);                   // a frame later

// The same as the camera has it.
Look look_of(const ped::Vec3& front, const ped::Vec3& camera, float tilt, const ped::Vec3& player);
void camera_of(const Look& look, const ped::Vec3& player, ped::Vec3& front, ped::Vec3& camera);

}  // namespace sampde::follow
