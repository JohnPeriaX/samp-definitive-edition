#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "game/ped.h"
#include "game/rotation.h"

// Who stands on something that moves goes with it. The packets say on what and where, when it is a vehicle somebody
// drives, a railway wagon or an object that moves, and in every frame the player is put there (samp.dll 0.3.7-R1, 0x11130).
// Those of our versions before 1.2.0 did not, nor does anybody's about a vehicle that rolls with nobody at the wheel: they
// only tell where in the world, and that is where its owner sees the vehicle: at 200 km/h ten metres behind the one here,
// with one packet more and with the next one less, so ten people on a pickup flew about it like flies. For them the place on
// it is worked out. Two things are not known of each: how far to the front it stands, and by how much its packets are behind
// the vehicle here. While the vehicle stands still a packet says the first exactly, while it drives only both together: what
// is known of the one tells the other (a Kalman filter). One who is met at speed is supposed where the vehicle is as high as
// its feet.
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
    int on = -1;             // the vehicle, or for a told place: as in net::Surf
    bool told = false;       // the packets say where
    ped::Vec3 at;            // its place there
    ped::Vec3 goes;          // told, while it walks about there: per tick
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
// The packet itself says on what and where: `at` from the middle of the thing. then: how that was when its owner sent it.
void told(Stand& s, int id, const Pose& then, const ped::Vec3& at, const Packet& p);
constexpr float kUsuallyBehind = 8.0f;  // ticks: so much older is what a packet tells than what the vehicle does here

struct Place {
    ped::Vec3 position, speed;
    float heading = 0;
};
// Every frame: where the player is on the vehicle that is `now` there. here: where its ped is.
Place place(Stand& s, const Pose& now, const ped::Vec3& speed, const ped::Vec3& turn, const ped::Vec3& here, float ticks);
// The vehicle moves, or did a moment ago: before and after that the player stands on it by itself.
bool carries(const Trail& trail);

// Our own player, by samp.dll's rule (0x3600, 0x3460): as long as no key moves it, it stays where it stands on the thing,
// whatever the physics makes of the two; when it walks, its place there is what comes of that. The others hear of it, and
// put it there. One that has lost its hold is still on it for two seconds. (There it hangs in the air then, or is dragged
// along over the road: ours falls, and stands on what it comes down on.)
class Own {
public:
    struct Frame {
        uint64_t ms = 0;
        int under = 0;           // the thing under its feet, as in net::Surf, if it takes somebody along; 0 = none
        bool stands = false;     // it has solid ground under its feet,
        bool elsewhere = false;  // but not that thing
        bool moves = false;      // by its keys, or because it jumps, falls over, gets into a vehicle...
    };
    enum class Do { nothing, note, put };  // nothing: it is on nothing; note: its place there; put: it there
    Do step(const Frame& f);
    void clear() { *this = {}; }

    int on() const { return on_; }
    ped::Vec3 at;  // its place on it, for the caller to note

private:
    static constexpr uint64_t kKeptMs = 2000;
    int on_ = 0;
    uint64_t touched_ = 0;
    bool landed_ = false;  // it stands there and has not moved since: a bump does not throw it off
};

}  // namespace sampde::aboard
