#pragma once

#include <cstdint>

// SA-MP's drive-by: a passenger leans out of the window and shoots where it looks. The task for it is the game's own
// (CTaskSimpleGangDriveBy): samp.dll gives it its player on the horn's key, and another player when the packets say so
// (0xa7850), and takes it away again (0xa7940). Game thread only, among the scripts.
namespace sampde::driveby {

bool install();

bool leans(uintptr_t ped);
bool can(uintptr_t ped);       // as a passenger, out of this vehicle, with the gun in its hand
bool lean_out(uintptr_t ped);  // false: it can not. The game begins with it a frame later
void sit_back(uintptr_t ped);  // with the rest of the animation; nothing for one that sits

// Where the game lets a passenger lean out (SA's CVehicle::CanPedLeanOut): not of aircraft, boats, trains and those whose
// people sit in the middle of them; of a bus only next to its driver. animations: the vehicle's own ones for its people.
constexpr bool may_lean(int kind, int animations, bool in_front) {
    constexpr int kBenches = 0xd, kFirstClosed = 0xe, kLastClosed = 0x12, kFirstCraft = 3, kLastCraft = 6;
    if (animations == kBenches) return in_front;
    if (animations >= kFirstClosed && animations <= kLastClosed) return false;
    return kind < kFirstCraft || kind > kLastCraft;
}

}  // namespace sampde::driveby
