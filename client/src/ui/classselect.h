#pragma once

#include <windows.h>

#include <cstdint>

namespace sampde::overlay {
struct Frame;
}

// SA-MP's class selection, until the player spawns: the bar with "<<", ">>" and "Spawn" at the lower edge, the arrow
// keys and Shift. The rules are those of CLocalPlayer::ProcessClassSelection (samp.dll 0.3.7 0x10005ef0): nobody
// spawns without having asked for it, a server may throw out who does.
namespace sampde::classselect {

// What to do now.
struct Asks {
    int cls = -1;        // ask the server for this class
    bool spawn = false;  // ask it to spawn
    int sound = 0;       // one of SA's sounds to play where the player is, 0 = none
};

// Game thread.
void begin(int classes, bool died);  // the player has to choose; died: a key it still holds does not count yet
void end();                          // it spawned, or the session is over
bool on();                           // between the two
void answer(bool may_take);          // the server's answer for a class
void refused();                      // and for the spawn
// Every frame. waits: a dialog is open, the player comes back to the choice later; hidden: it spectates.
Asks update(bool waits, bool hidden, uint64_t now_ms);
bool wants_pointer();
bool handle_message(const MSG& msg);  // true: the game must not see it

// F4: after the next death the player wants to choose again.
void ask_again();
bool take_ask_again();  // once for every time

// Render thread.
void draw(const overlay::Frame& f);

}  // namespace sampde::classselect
