#pragma once

#include <cstdint>

#include "game/ped.h"

// What the server puts into the world stays where the server says, floor or not. Its actors and vehicles come before the
// objects they stand on, and far from the player, where the game has loaded nothing solid: there they fell out of the
// world, and the game put a vehicle that came below -100 on the nearest road. Game thread only.
namespace sampde::footing {

// Whether one thing is held at its place: until something solid is under it, and again when that is gone.
class Watch {
public:
    enum class Do { kNothing, kHold, kLetGo };

    // `held`: it is now; `found`: something solid lies under its place, at `floor`; `feet`: how far down the thing itself
    // reaches. kHold: back to its place, where nothing moves it.
    Do look(bool held, bool found, float floor, float feet);

private:
    float floor_ = 0;  // what it was let down on
    int sunk_ = 0;     // times it went through that
};

// Something solid (a building, an object of the server, with `but` any vehicle except that one) within `reach` metres
// under p; its height. What the server has attached to `but` or `whose` is no floor.
bool floor_under(const ped::Vec3& p, float reach, float& height, uintptr_t but = 0, uintptr_t whose = 0);
bool hangs_on(uintptr_t thing, uintptr_t carrier);  // also by way of another object

// Nothing moves a held ped, and it does not take itself for falling; its animations go on.
void hold(uintptr_t ped);
void let_go(uintptr_t ped);
bool held(uintptr_t ped);

bool install();

}  // namespace sampde::footing
