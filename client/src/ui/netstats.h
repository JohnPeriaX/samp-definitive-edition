#pragma once

#include <cstdint>

namespace sampde::overlay {
struct Frame;
}

// F5: how the connection and the game are doing, in the chat's place while the key is held, as SA-MP has it. SA-MP
// writes RakNet's figures in rows of small English text there; this is a window with what they mean.
namespace sampde::netstats {

struct Figures {
    bool online = false;
    uint32_t ping = 0;                // ms
    float in_kb = 0, out_kb = 0;      // per second
    uint64_t received = 0, lost = 0;  // messages of the server since we connected
    uint64_t sent = 0, resent = 0;    // our own
    uint64_t queued = 0;              // of them, not sent yet
    // and the game's
    int vehicles = 0, objects = 0, people = 0;
    uint32_t shot_comp = 0;  // SA-MP's ShotCompMode: 0 full, 1 by the place only, 2 off
    uint32_t send_rate = 0;  // ms between two reports of where the player is
};

void toggle();          // from the help: shown until F5 is let go
void hold(bool down);   // F5 down or let go
bool visible();         // the chat is not drawn then
// Game thread, once a second at least: the panel shows the last minute. now: ms.
void publish(const Figures& figures, uint64_t now);
void draw(const overlay::Frame& f);  // render thread

}  // namespace sampde::netstats
