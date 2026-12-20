#pragma once

#include <cstdint>

namespace sampde::overlay {
struct Frame;
}

// F5: how the connection is doing, like SA-MP's figures of the network.
namespace sampde::netstats {

struct Figures {
    bool online = false;
    uint32_t ping = 0;                // ms
    float in_kb = 0, out_kb = 0;      // per second
    uint64_t received = 0, lost = 0;  // messages of the server since we connected
    uint64_t sent = 0, resent = 0;    // our own
};

void toggle();
bool visible();
void publish(const Figures& figures);  // game thread
void draw(const overlay::Frame& f);    // render thread

}  // namespace sampde::netstats
