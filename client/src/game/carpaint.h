#pragma once

// The paint of vehicles. SA-MP has 256 colours, this game the 128 of San Andreas: it leaves the eighth bit away. And
// tuning parts take the vehicle's colour also under a paintjob, as in San Andreas. Game thread only.
namespace sampde::carpaint {

inline constexpr int kGameColours = 128;

void install();
void linear(int colour, float out[4]);  // one of SA-MP's 256 as this game keeps its own ones

}  // namespace sampde::carpaint
