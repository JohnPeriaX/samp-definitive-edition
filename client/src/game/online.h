#pragma once

// SA-MP session glue, game thread only: connects once our script shows the connecting view,
// turns server events into chat lines and script commands, and feeds the on-foot sync with
// the player position the script reports.
#include <cstdint>

namespace sampde::online {

void tick();

// Every frame while our MAIN script runs: the place for native script commands.
void script_tick();

// Hooks the process exit so the server hears that we left instead of timing us out.
void install_exit_hooks();

// Other players: the ped of one, 0 when it has none here; and whose an entity is (its ped, or a vehicle it
// drives), -1 = nobody's.
uintptr_t ped_of(int player);
int player_of(uintptr_t entity);

bool in_session();
bool same_team(int player);  // as the local player, set by the server's SetPlayerTeam: they do each other no harm

}  // namespace sampde::online
