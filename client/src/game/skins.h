#pragma once

// The skins SA-MP has and the game keeps elsewhere.
namespace sampde::skins {

// Once, when the scripts run: the characters of the story become skins like any other. Those SA-MP has at ids the game
// leaves empty (1..289) get a ped model of their own; 290..299, the game's slots for the characters of its missions, get
// the character SA-MP has there.
void prepare();

// False: this game cannot show the skin. No such ped (74; SA-MP's police of 0.3.7, 300..311), a ped without a body here
// (288, the desert sheriff; of the story 5 bb, 208 suzie, 299 claude), or one the game already failed on. Putting a skin
// without a body on a ped crashes the game (seen 2026-12-21 with 288).
bool usable(int model);

// What a ped of the server's skin `model` wears here: the skin itself when usable, else the nearest one this game has
// (288 -> 283, the country sheriff; 300..311 -> this game's police; 74 -> CJ, as SA-MP does), else -1. Game thread.
int shown(int model);

// The game failed to put this skin on a ped: from now on it is not used.
void failed(int model);

}  // namespace sampde::skins
