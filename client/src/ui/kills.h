#pragma once

#include <cstdint>
#include <string>

namespace sampde::overlay {
struct Frame;
}

// Who killed whom and with what (SendDeathMessage), at the right edge: the place, the order and the rules of SA-MP's
// CDeathWindow (samp.dll 0.3.7 0x66640), on dark plates and with this game's own pictures of its weapons.
namespace sampde::kills {

// Game thread. killer: empty for a death nobody has caused. Colours 0xRRGGBB. reason: WEAPON_*, 49..54 for what is no
// weapon, 200 and 201 for a player who comes and goes. own: one of the two is the player at this PC.
void add(const std::string& killer, uint32_t killer_rgb, const std::string& victim, uint32_t victim_rgb, int reason, bool own = false);
void clear();
void toggle();  // F9

// Render thread.
void draw(const overlay::Frame& f);

}  // namespace sampde::kills
