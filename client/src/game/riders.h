#pragma once

#include <cstdint>

#include "game/getting.h"
#include "game/ped.h"
#include "game/remote.h"

// Other players and the vehicles they get into, sit in and get out of. The server tells when somebody starts
// to get in or out (the game plays the animation for that), and every packet tells where its sender sits. What
// the game has not managed by then is put right at once.
namespace sampde::riders {

struct Rider {
    int vehicle = -1;        // by its last packet, -1 = on foot
    int seat = 0;
    uint64_t seated_us = 0;  // when the packets from this seat began
    Getting getting;         // in
    bool leaving = false;
    uint64_t leave_us = 0;
    bool started = false;    // the game has been told to play that it gets out
};

// From the server. Times are net::now_us().
void enters(Rider& r, int vehicle, bool as_passenger, uint64_t now);
void leaves(Rider& r, uint64_t now);
void sits(Rider& r, int vehicle, int seat, uint64_t now);      // a packet from inside a vehicle
// A packet from outside: its special action, whether it holds the stick, how fast it goes.
void walks(Rider& r, int action, bool stick, float speed, uint64_t now);
void gone(Rider& r);                                           // not streamed in any more

// Every frame among the scripts. where: its last synced position.
void update(Rider& r, remote::Player* p, const ped::Vec3& where, uint64_t now);

int free_passenger_seat(uintptr_t vehicle);                    // the first one, -1 = full
constexpr int kNearestSeat = -1;                               // a passenger's: at the free door nearest to the ped
constexpr int kWalkTimeMs = 3000;                              // then the game puts it into the seat (samp.dll 0xa6cd0)
void enter(uintptr_t ped, uintptr_t vehicle, int seat, int walk_ms = kWalkTimeMs);  // these two with the animation
void leave(uintptr_t ped, uintptr_t vehicle);
ped::Vec3 beside(uintptr_t vehicle, int seat);                 // a place to stand next to that door

}  // namespace sampde::riders
