#pragma once

#include <cstdint>

// The paint of vehicles. SA-MP has 256 colours, this game the 128 of San Andreas: it leaves the eighth bit away. And
// tuning parts take the vehicle's colour also under a paintjob, as in San Andreas. Game thread only.
namespace sampde::carpaint {

inline constexpr int kGameColours = 128;

void install();
void linear(int colour, float out[4]);  // one of SA-MP's 256 as this game keeps its own ones

// A server's paintjob as this game may be given it: it does not look how long the vehicle's own list is and reads on
// behind it. kPlain takes a paintjob off, as a number San Andreas has no picture for does there. kKeep: SA-MP does
// nothing, which is with every number above 3 (231 is what arrives of the 999 of many servers).
inline constexpr int kPlain = -1, kKeep = -2;
int paintjob(uintptr_t car, int number);

}  // namespace sampde::carpaint
