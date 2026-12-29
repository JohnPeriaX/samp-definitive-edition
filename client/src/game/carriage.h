#pragma once

#include <cstdint>

// The parts of a vehicle that its driver moves with keys of their own: the ramp of a Packer, the bed of a dumper, the
// blade of a dozer, the forks of a forklift, the hook of a tow truck, the drum of a cement truck, the nozzles of a Hydra.
// SA-MP's packets have the keys (numpad 8 and 2 with SA's own settings), and everybody's game moves the part by them; for
// the nozzles they also have the angle, and in the same place how far a motorbike leans. This game has one key that sends
// a part all the way there or back, and one wish for all the vehicles there are: with our ramp up, everybody's went up.
// Hydraulics are the same matter: in SA the horn takes a car up and down, the number pad tilts it, and with the key of the
// special missions it stands on all four for as long as that is held.
namespace sampde::carriage {

// SA-MP's bits, and what they do to the right stick of SA's pad (samp.dll 0.3.7-R1, 0xa9be0): -128 is up and left.
constexpr uint16_t kUp = 0x800, kDown = 0x1000, kLeft = 0x2000, kRight = 0x4000;
constexpr uint16_t kHorn = 0x2, kMission = 0x200;
constexpr int up_down(uint16_t keys) { return (keys & kDown ? 128 : 0) - (keys & kUp ? 128 : 0); }
constexpr int left_right(uint16_t keys) { return (keys & kRight ? 128 : 0) - (keys & kLeft ? 128 : 0); }

constexpr int kHydra = 520, kMixer = 524;

struct Part {
    int down = 0;            // which way it goes with the stick down: 1 = on, -1 = back; 0: there is none
    int most = 0;            // from 0 to this
    float on = 0, back = 0;  // how fast, a tick (1/50 s)
};
constexpr Part part(int model) {
    switch (model) {
    case 406: case 443: case 486: case 592: return {1, 2500, 10, 10};  // dumper, Packer, dozer, Andromada
    case 530: return {-1, 2500, 10, 20};                               // forklift
    case 525: case 531: return {-1, 20000, 768, 256};                  // tow truck, tractor: the hook is down at 20000
    case kHydra: return {1, 5000, 25, 25};                             // it hovers at 5000
    default: return {};
    }
}

// Where a part is after a frame in which it goes that way (1, -1 or 0). left: less than a step, kept for the next frame.
// The game throws that away: at 144 frames a second a ramp went at 86 % of its speed and was not up yet when its driver
// let go of the key.
int moved(const Part& p, int from, int way, float ticks, float& left);

// `special` of a driver's packet. A Hydra: the angle of its nozzles and, in the upper half, the one of the frame before.
constexpr uint32_t pack(uint16_t angle, uint16_t before) { return angle | uint32_t{before} << 16; }
// Something on two wheels: its lean, a float. False: nonsense, samp.dll (0xb1d80) takes -1 to 1.
bool lean_of(uint32_t special, float& lean);

// How a two-wheeler of another player leans. SA-MP gives it its driver's lean with every packet and leaves the rest to the
// game, which works a lean out of what the wheels do. But they fight the push that every packet gives them: ten times a
// second it leaned as far as its driver's and at once some degrees less, most of all to see for somebody on its back seat.
// Here the packets alone say how it leans, evenly from one to the next.
class Lean {
public:
    void hear(uint32_t special, float every);  // every: ticks between two packets
    bool told() const { return told_; }        // false: the driver's game leaves it at nothing, so ours works it out
    float next(float from, float ticks);       // from: how it leaned in the last frame

private:
    float to_ = 0, left_ = 0;  // ticks until it leans like that
    bool told_ = false;
};
bool on_two_wheels(uintptr_t car);
float lean(uintptr_t car);
void lean(uintptr_t car, float angle);  // after the game's own step for it

// theirs: the keys of the player whose vehicle the game's code runs for at that moment, null: not another player's.
// ours: what our own player holds down of the number pad and of kMission.
void install(const uint16_t* (*theirs)(), uint16_t (*ours)());
uint32_t told(uintptr_t car);                // for our packet: its `special`,
uint16_t keys(uintptr_t car);                // and the keys that move its part as this game's key does it here
void hear(uintptr_t car, uint32_t special);  // from another player's: where the nozzles of a Hydra are

}  // namespace sampde::carriage
