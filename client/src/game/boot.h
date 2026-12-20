#pragma once

#include <windows.h>

namespace sampde::boot {

// True if `exe` is the SanAndreas.exe build the offsets were taken from.
bool is_supported_exe(HMODULE exe);

// Installs the game hooks. Call once, on the game thread, before the first tick().
void install(HMODULE exe, HMODULE self);

// Boot state machine: skip the intro, go straight into a new game. Game thread only.
void tick();

}  // namespace sampde::boot
