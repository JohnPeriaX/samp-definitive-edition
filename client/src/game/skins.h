#pragma once

// The skins SA-MP has and the game keeps elsewhere.
namespace sampde::skins {

// Once, when the scripts run: 290..299 are the game's slots for the characters of its missions. Each one gets the
// character SA-MP has there, then they load like any other skin.
void prepare();

// False: this game cannot show the skin. No such ped (SA-MP's police of 0.3.7, 300..311), a ped without a body of its
// own (288, the desert sheriff; the special characters this game lacks: ogloc, maddogg, claude), or one the game
// already failed on. Putting a skin without a body on a ped crashes the game (seen 2026-12-21 with 288).
bool usable(int model);

// What a ped of the server's skin `model` wears here: the skin itself when usable, else the nearest one this game has
// (288 -> 283, the country sheriff; 300..311 -> this game's police), else -1. Game thread.
int shown(int model);

// The game failed to put this skin on a ped: from now on it is not used.
void failed(int model);

}  // namespace sampde::skins
