#pragma once

// Ped models for ids the game leaves empty.
namespace sampde::pedmodels {

// A ped model `name` for the id `model`, walking as `walk` (an animation group). The game finds its body by the name, as
// it does for the special characters. Game thread, once the game has read its peds.ide. False: not made, all is as before.
bool add(int model, const char* name, const char* walk);

}  // namespace sampde::pedmodels
