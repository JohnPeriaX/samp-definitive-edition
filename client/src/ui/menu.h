#pragma once

#include <windows.h>

#include "ui/dialog.h"

// The client's own menus and its function keys: F1 what can be pressed, F2 the commands built into the client, F3 its
// settings. The menus are dialogs like those of the server. Game thread only.
namespace sampde::menu {

bool handle_message(const MSG& msg);            // true: the game must not see it
void answered(const dialog::Response& answer);  // a dialog of ours, dialog::kLocal and above
void tick();                                    // every frame

}  // namespace sampde::menu
