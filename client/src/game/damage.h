#pragma once

#include <cstdint>
#include <vector>

// Who hurts whom, reported and judged as SA-MP does it: samp.dll hooks CPedDamageResponseCalculator::
// ComputeDamageResponse (its 0x9ee80), which every shot, punch, fall, crash and fire goes through, and tells the server
// from there (RPC 115, for its actors 177). Only that is damage. Health that goes another way is nobody's business: sent
// as damage by a weapon that does not exist, 1.6 points of the story's hunger got a player kicked as a cheater.
// Game thread only.
namespace sampde::damage {

constexpr int kNobody = 0xFFFF;

struct Report {
    enum class Kind : uint8_t { Taken, Given, ToActor } kind = Kind::Taken;
    int other = kNobody;  // the player at the other end, or the actor
    float amount = 0;     // of the whole hit, however little health was left
    int weapon = 0;       // WEAPON_*, 49..54 for what is no weapon
    int part = 3;         // BODY_PART_*
};

bool install();
void take(std::vector<Report>& out);  // what has come since the last call

// EnableVehicleFriendlyFire, whose name says the opposite of what it does: the vehicle this player drives takes no harm
// from players of its own team (samp.dll 0.3.7-R1 0xa0500).
void spare_vehicles(bool on);

}  // namespace sampde::damage
