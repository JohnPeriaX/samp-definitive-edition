#pragma once

#include <iterator>

#include "game/ped.h"

// Where the passengers of a bus sit. A bus of this game takes eight, but its model names two places only: next to the
// driver, which in a bus is the air over the steps of its door, and on those steps. The original puts all of them there
// and does not draw them ("render ped in car" is off in a bus); this game sets the same mark and draws them all the same,
// up to six in one another. Here everybody has a seat.
namespace sampde::seats {

using Place = ped::Vec3;  // in the vehicle: to the right, forward and up from its middle

// The city bus has two benches behind its driver, and a wall behind those: four can be seen through the windscreen, the
// others are behind that wall, where nothing can. The driver's seat point is at the back edge of the cushion and 7 cm
// above it, so are these. The coach's windows are all dark; its places only keep the names over the heads apart.
inline constexpr Place kBus[] = {{0.98f, 3.68f, 0.62f}, {-0.98f, 3.68f, 0.62f}, {0.50f, 3.68f, 0.62f}, {-0.50f, 3.68f, 0.62f},
                                 {0.98f, 2.40f, 0.62f}, {-0.98f, 2.40f, 0.62f}, {0.50f, 2.40f, 0.62f}, {-0.50f, 2.40f, 0.62f}};
inline constexpr Place kCoach[] = {{0.98f, 3.30f, 0.37f}, {-0.98f, 3.30f, 0.37f}, {0.50f, 3.30f, 0.37f}, {-0.50f, 3.30f, 0.37f},
                                   {0.98f, 1.30f, 0.37f}, {-0.98f, 1.30f, 0.37f}, {0.50f, 1.30f, 0.37f}, {-0.50f, 1.30f, 0.37f}};

// Of a passenger's seat, 1 = the first, in a vehicle of that model. Null: the game's own place is right.
constexpr const Place* of(int model, int seat) {
    if (seat < 1 || seat > static_cast<int>(std::size(kBus))) return nullptr;
    return model == 431 ? &kBus[seat - 1] : model == 437 ? &kCoach[seat - 1] : nullptr;
}

// Which vehicle the passenger's key means: the one with the least of this, negative: too far. SA-MP takes the one whose
// middle is nearest, locked or full. The middle of a bus is 5 m from its door: a locked car in the next lane was meant
// instead. So the way to its body counts, and one that lets nobody in comes after those that do.
constexpr float kReach = 8.0f;  // to the middle, like SA-MP
constexpr float kReachBody = 3.0f, kClosed = 3.0f;
constexpr float rank(float to_middle, float to_body, bool lets_in) {
    if (to_middle >= kReach && to_body >= kReachBody) return -1;
    return to_body + (lets_in ? 0 : kClosed);
}

// Which seat somebody has who came into view and has not said a word since, because its game is paused or its window is
// behind another one. The server has told where it is, but not that it is in a vehicle: in SA-MP it stands in the middle
// of its car until its first packet. `at`: that place, in the vehicle; `front`, `rear`: the model's own seats on the
// right; `astride`: on a bike or a quad. open.mp has everybody at the vehicle's own place, driver or not. SA-MP's server
// has a passenger where its packets say it is, on its seat. -1: it stands there on its own feet.
constexpr float kSamePlace = 0.1f, kSameSeat = 0.35f;
constexpr int kAnySeat = 0;  // the wheel, if nobody else has it
constexpr int guess(const Place& at, const Place& front, const Place& rear, int passengers, bool astride) {
    const auto near_to = [&at](float x, float y, float z, float reach) {
        const float dx = at.x - x, dy = at.y - y, dz = at.z - z;
        return dx * dx + dy * dy + dz * dz <= reach * reach;
    };
    if (near_to(0, 0, 0, kSamePlace)) return kAnySeat;
    const Place first = astride ? rear : front;
    if (passengers >= 1 && near_to(first.x, first.y, first.z, kSameSeat)) return 1;
    if (astride) return -1;
    if (passengers >= 2 && near_to(-rear.x, rear.y, rear.z, kSameSeat)) return 2;
    return passengers >= 3 && near_to(rear.x, rear.y, rear.z, kSameSeat) ? 3 : -1;
}
int guess(uintptr_t vehicle, const Place& at);

bool install();

// Where the game itself, and so SA-MP, has a passenger that sits elsewhere here: the server hears of that place.
// Anybody else's position. Game thread only.
Place told(uintptr_t ped);

}  // namespace sampde::seats
