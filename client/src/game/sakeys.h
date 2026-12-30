#pragma once

// Enter gets in and out of vehicles as in San Andreas, beside this game's own key for that. Everything else is on the keys
// of the game's own settings, which are not touched: an Enter that the player has given to something else stays with it.
namespace sampde::sakeys {

// Whether this game binds Enter to an action as it is delivered.
bool usual(int action);

bool install();
void update();  // every turn of the scripts

}  // namespace sampde::sakeys
