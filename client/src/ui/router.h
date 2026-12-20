#pragma once

#include <windows.h>

// Which part of our UI gets a message of Windows first, and whether one of them needs the mouse. Game thread only.
namespace sampde::router {

bool handle_message(const MSG& msg);  // true: the game must not see it
bool wants_pointer();

}  // namespace sampde::router
