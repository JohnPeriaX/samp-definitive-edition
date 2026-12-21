#pragma once

#include <cstdint>

// The engine's sounds of the vehicle our player drives (CAEVehicleAudioEntity). Game thread only.
namespace sampde::enginesound {

// This game plays an engine's old sound on until the new one can be heard, so that there is no gap. With the engine
// off no new one ever starts and the old one went on for good. Ends them the way the game's own code does once the new
// one plays (0x1021fe2). How many there were.
int end_old(uintptr_t vehicle_audio);

}  // namespace sampde::enginesound
