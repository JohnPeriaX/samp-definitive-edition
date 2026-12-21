#pragma once

#include <windows.h>

#include <string>

// What the player types with: shown where text is typed.
namespace sampde::keyboard {

void note(const MSG& msg);  // game thread, every message: Caps Lock is what the window's thread has heard of it
bool caps();
std::string layout();  // UTF-8, as the task bar of Windows writes it: "ENG", "РУС", "УКР", ...

}  // namespace sampde::keyboard
