#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "game/ped.h"
#include "game/rotation.h"

// Who stands on something that moves goes with it. On a boat, a railway wagon or a moving object the packets say where
// (samp.dll 0.3.7-R1, 0x11130: put there in every frame). On any other vehicle they only say where in the world, and that
// is where its owner sees the vehicle: at 200 km/h ten metres behind the one here, with one packet more and with the next
// one less, so ten people on a pickup flew about it like flies. They are kept at their places on it instead. Two things are
// not known of each: how far to the front it stands, and by how much its packets are behind the vehicle here. While the
// vehicle stands still a packet says the first exactly, while it drives only both together: what is known of the one tells
// the other (a Kalman filter). One who is met at speed is supposed where the vehicle is as high as its feet.
namespace sampde::aboard {

struct Pose {
    double time = 0;  // ticks
    ped::Vec3 position;
    rot::Quat rotation;
};
ped::Vec3 into(const Pose& p, const ped::Vec3& world);  // from its middle to the right, forward and up
ped::Vec3 out_of(const Pose& p, const ped::Vec3& at);   // and back

// The way a vehicle has come here lately.
class Trail {
public:
    void add(const Pose& now);  // every frame
    void clear() { count_ = 0; }
    int count() const { return count_; }
    const Pose& operator[](int k) const { return poses_[static_cast<size_t>(newest_ + k) % kMost]; }  // 0 = now, then back in time
    Pose before(float ticks) const;  // as it was so long ago; less than 0: as it will be
    float way(float ticks) const;    // metres from there to here
    ped::Vec3 speed(float ago) const;  // per tick, about so many ticks ago

private:
    static constexpr int kMost = 64;
    std::array<Pose, kMost> poses_;  // round and round
    int newest_ = 0, count_ = 0;
};

struct Size {
    ped::Vec3 low, high;  // of its body, from its middle
};
using Top = std::function<bool(float right, float front, float& up)>;  // how high it is there

// What a packet of a player on foot says.
struct Packet {
    ped::Vec3 place, speed;
    float heading = 0;     // radians
    bool walks = false;    // it holds a key that moves it
    double time = 0;       // ticks: when it should have come
    float share = 0;       // 0..1, another one for every player
};

// Of one player.
struct Stand {
    int on = -1;             // the vehicle, or for a told place: as in FootSync::on
    bool told = false;       // the packets say where
    ped::Vec3 at;            // its place there
    float turned = 0;        // which way it looks, against the vehicle, radians
    float behind = 0;        // ticks its packets are behind the vehicle here
    float unsure_at = 0, unsure_behind = 0, both = 0;  // of at.y and of behind: their variances, their covariance
    double last = 0;         // the time of its last packet
    int packets = 0;         // since it stands on it
    int strays = 0;          // packets in a row that say something else
    int maybe = -1, fits = 0;  // before: the vehicle it seems to stand on, by so many packets
    ped::Vec3 shown;         // where it is seen
    float shown_turned = 0;
    bool shows = false;
};

// Where to the front somebody stands whose feet are that high.
float front_of(const Size& size, const Top& top, float right, float feet, float share);
// A packet of a player against one vehicle. True: it stands on it.
bool tell(Stand& s, int id, const Trail& trail, const Size& size, const Packet& p, const Top& top);
// And against all those near.
struct Carrier {
    int id = -1;
    const Trail* trail = nullptr;
    Size size;
    Top top;
};
void tell(Stand& s, std::vector<Carrier>& near_it, const Packet& p);
// The packet itself says on what and where: `at` from the middle of the thing that is `now` there.
void told(Stand& s, int id, const Pose& now, const ped::Vec3& at, const Packet& p);

struct Place {
    ped::Vec3 position, speed;
    float heading = 0;
};
// Every frame: where the player is on the vehicle that is `now` there. here: where its ped is.
Place place(Stand& s, const Pose& now, const ped::Vec3& speed, const ped::Vec3& turn, const ped::Vec3& here, float ticks);
// The vehicle moves, or did a moment ago: before and after that the player stands on it by itself.
bool carries(const Trail& trail);

}  // namespace sampde::aboard
