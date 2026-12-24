#pragma once

#include <cstdint>
#include <string>

#include "game/platerules.h"
#include "game/ue.h"

// The numbers on the plates of vehicles (SetVehicleNumberPlate). A vehicle's blueprint writes them with letters of this
// game on each of its plates; what those cannot say is written on the same places with letters made here. SA-MP shows a
// new number once the vehicle is made anew, here it is there at once. Game thread only.
namespace sampde::plates {

struct Shown {
    ue::Ref actor;
    bool made = false;  // with letters made here
};
bool put(uintptr_t actor, const std::string& server_text, Shown& shown);

}  // namespace sampde::plates
