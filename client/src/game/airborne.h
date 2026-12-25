#pragma once

#include <cstdint>
#include <functional>

// Other players who jump and fall. A jump is over in half a second, four or five packets long, so the game jumps by itself,
// started by the key in the packets, as in SA-MP. The packets that come while it leaves the ground were sent before their
// player did: they are not listened to until one of them comes out of the air. From then on they lead, on the curve of
// everything that falls. One that is above the ground of its player comes down by itself and lands on the ground of this
// game; only where there is none it stays as high as its player is.
namespace sampde::airborne {

enum class Told : uint8_t {
    kGround,  // the player stands on something,
    kLeaves,  // is about to jump,
    kAir,     // jumps or falls,
    kElse,    // or goes up and down without falling: climbs, swims, hangs on a parachute, stands on something that moves
};
// animation: SA-MP's number of it; up, before: how fast it goes up by this packet and by the last one, per tick.
Told told(int animation, float up, float before);

struct Packet {
    int animation = 0;
    float up = 0;
    bool jump = false;    // the key to jump has gone down
    bool flies = false;   // with a jetpack
    double time = 0;      // ticks: when it came
};

// What the game does with it right now.
enum class Task : uint8_t {
    kNone,
    kLeaps,  // gets ready to jump,
    kFlies,  // jumps or falls,
    kLands,  // has come down,
    kClimbs,
};

struct Now {
    double time = 0;          // ticks
    float z = 0, up = 0;      // how high it is, and how fast it goes up by the game
    float to = 0, to_up = 0;  // the same by the packets
    bool stands = false;
    bool swims = false;
    Task task = Task::kNone;
};

struct Step {
    float up = 0;            // how fast it is to go up
    bool alone = false;      // the game says too how fast it goes over the ground
    bool leaps = false;      // the game does not take the key: the jump is to be started for it
    bool takes_off = false;  // it is in the air from now on, without a jump of its own
    bool lifts = false;      // it comes up from the ground: its player stands on something higher
};

class Flight {
public:
    void packet(const Packet& p);
    bool falls() const { return falls_; }  // by the packets: it goes the way of everything that falls
    float took() const { return took_; }   // the player's own time between the last two of them, for follow::add
    bool alone() const { return alone_; }  // it has jumped, and no packet has said so yet
    bool jumps(double time) const;         // the game is to see the key to jump go down
    void sees(Task task);                  // what the game does with it, in every frame without a step
    // Once per frame. ground: is there something to stand on so far below the middle of it?
    Step step(const Now& now, const std::function<bool(float down)>& ground);

private:
    static constexpr double kNever = -1e9;

    Told told_ = Told::kGround;
    Task task_ = Task::kNone;
    bool falls_ = false, alone_ = false;
    bool nothing_ = false;     // there is no ground for it here
    float took_ = 0;
    float up_ = 0;             // by the last packet,
    double came_ = kNever;     // which came then
    double pressed_ = kNever;  // the key went down, and the game has not taken it yet
    double left_ = kNever;     // it left the ground alone,
    double raised_ = kNever;   // or was taken off it
    double looked_ = kNever;   // when the ground was looked for
    double lower_ = kNever;    // since then it stands lower than its player
};

// Of the game. Game thread only.
bool install();
Task task_of(uintptr_t ped);
void leap(uintptr_t ped);  // see Step
void take_off(uintptr_t ped);
void lift(uintptr_t ped);

}  // namespace sampde::airborne
