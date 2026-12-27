#pragma once

#include <cstdint>

// San Andreas has two keys for most of what a player does, this game has one of them: F gets into a vehicle, Enter does
// nothing. Online the others do what they do in SA-MP. The player's settings of the game are not touched, and a key that
// they have given to something else stays with it.
namespace sampde::sakeys {

// Where a key does what: Q and E change the weapon on foot and look aside in a car.
enum Place : uint8_t { kNowhere = 0, kFoot = 1, kCar = 2, kBicycle = 4, kAircraft = 8, kHydra = 16, kJetpack = 32 };

// The game's numbers of the keys, along the rows of a keyboard.
constexpr int kKeyCount = 127, kMouseLeft = kKeyCount;

// The state of an action by its second keys, as the game counts them: 0 = just let go, 1 = up, 2 = just pressed, 3 = held.
// state: that of a key; free: the player has not given it to something else. way: which end of an axis it is, -1 or 1.
using StateFn = int (*)(int key);
using FreeFn = bool (*)(int key);
int second(int action, uint8_t place, StateFn state, FreeFn free, float& way);

// Whether this game binds a key to an action as it is delivered.
bool usual(int key, int action);
bool is_ours(int key);

bool install();
void update();  // every turn of the scripts

}  // namespace sampde::sakeys
