#pragma once

#include <cstdint>

#include "game/rotation.h"
#include "net/samp.h"

// Vehicles with nobody at the wheel, and trailers. No player has them: the one nearest to a vehicle tells the server
// where it is, or the first passenger in it, and the others move theirs there (packet 209; samp.dll 0x1b8d0, 0x6bc0 and
// 0x121d0). Who pulls a trailer tells about that one as well (packet 210; 0x51b0 and 0x12520). Without the first the
// server keeps such a vehicle where its driver jumped out, and puts it back there when the next one gets in.
namespace sampde::adrift {

using ped::Vec3;

struct State {
    Vec3 position;
    rot::Quat rotation;
    Vec3 speed, turn;  // per tick (1/50 s), the turn in radians
};

// The place of a vehicle in the packets.
void write(const State& s, net::EmptySync& to);
void write(const State& s, net::TrailerSync& to);
State read(const net::EmptySync& s);
State read(const net::TrailerSync& s);

// --- what we tell ------------------------------------------------------------------------------

constexpr float kWithin = 90.0f;         // metres from our player
constexpr uint64_t kEveryMs = 100;
constexpr float kFarthestJump = 12.0f;   // metres from where the server has it: more looks like a teleport to it
constexpr float kAstray = 0.5f, kAstrayAfloat = 4.0f;  // metres: as far off the server's place it is left where it is

// Whether our player is the one to tell about a vehicle nobody sits in. `others`: where the other players are.
template <typename Places>
bool is_nearest(const Vec3& vehicle, const Vec3& me, const Places& others) {
    const auto squared = [&vehicle](const Vec3& p) {
        const float x = p.x - vehicle.x, y = p.y - vehicle.y, z = p.z - vehicle.z;
        return x * x + y * y + z * z;
    };
    const float mine = squared(me);
    if (!(mine <= kWithin * kWithin)) return false;
    for (const Vec3& p : others)
        if (squared(p) < mine) return false;
    return true;
}

// Whether there is something to tell. SA-MP tells of every vehicle around ten times a second, of those that stand still
// too. Here only of one that moves, until it has come to rest: this game's ground is not quite SA's, and nobody else's
// parked cars are to hop for that.
class Watch {
public:
    void settles();   // it was put somewhere: how it comes to rest there is nobody's business
    void rolls_on();  // somebody has left the wheel, or let go of the trailer
    // Every frame while it is free to move; floats: a boat is never quite still.
    bool look(const State& now, bool floats, uint64_t now_ms);
    void unheard();  // it moves, and the server does not hear of it from us
    // Once after that, when it rests: it has moved in this game alone and goes back to where the server has it. The
    // next one to get in would tell of a place far off, and the server would take the vehicle back with the player on it.
    bool astray(const Vec3& here, const Vec3& known, bool floats);
    // It goes off however often it is put back: it stands on a slope, and does so in this game alone.
    bool slides() const { return strays_ >= 2; }

private:
    enum class Mode : uint8_t { kSettles, kRests, kRolls } mode_ = Mode::kSettles;
    State rest_;
    uint64_t since_ = 0;  // in this mode
    uint64_t still_ = 0;  // since when it has not moved, 0 = it does
    bool unheard_ = false;
    int strays_ = 0;  // since somebody left the wheel
};

// The speed to tell of a vehicle with passengers only. One that gets faster with nobody at the wheel passes for a cheat
// on servers, and it can do so for a moment: down a hill, or by turning. `told`: the speed of the last packet.
Vec3 coasting(const Vec3& speed, const Vec3& told);

// --- what we hear -------------------------------------------------------------------------------

// `theirs` for one that stands on its wheels here: on this game's ground, which is not everywhere as high and as steep
// as SA's. Only a good way off, or tilted much more, it is really somewhere else.
State on_own_ground(const State& ours, State theirs);

// Ours stands as good as there, where theirs has come to rest.
bool rests_there(const State& ours, const State& theirs);

struct Correction {
    bool any = false, place = false;  // place: put it there; else only its rotation and speeds
    State to;
};
// samp.dll 0x12520: a trailer hangs on its cab, so half a metre is let pass.
Correction trailer(const State& ours, const State& theirs);

}  // namespace sampde::adrift
