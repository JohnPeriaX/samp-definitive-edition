#pragma once

#include <windows.h>

#include <string>
#include <vector>

#include "game/editrules.h"

namespace sampde::overlay {
struct Frame;
}

// The picture and the mouse of SA-MP's editor and of its choice of an object, see game/edit.h.
namespace sampde::editor {

struct View {  // of one frame
    bool on = false;
    bool mouse = false;      // ours; false: the player looks around
    Axis axes[3];
    // The editor: a handle at the end of each axis and a row of buttons. Without it only the axes: the object under the
    // cursor, with its text.
    bool handles = false;
    Mode mode = Mode::Move;
    bool scales = false;     // what is worn has a size too
    int dragged = kNone;
    std::string text;
    Point at;                // where that stands
};

struct Act {
    enum class Kind : uint8_t { Down, Up, Leave } kind;  // Leave: the escape key
    int button = kNone;                                  // under the cursor
};

// Game thread.
void publish(const View& view);
void take(std::vector<Act>& out);
bool cursor(float& x, float& y);      // pixels of the picture; false: it is not ours, or lies on another window of ours
bool wants_pointer();
bool handle_message(const MSG& msg);  // true: the game must not see it

void draw(const overlay::Frame& f);   // render thread

}  // namespace sampde::editor
