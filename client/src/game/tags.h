#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "game/ped.h"
#include "net/bitstream.h"
#include "net/samp.h"

// Everything written over the world: the name tags of other players, 3D text labels and chat bubbles.
// Finds where they are on the screen and hands them to ui/labels. Game thread only.
namespace sampde::tags {

struct PlayerView {
    int id = 0;
    ped::Vec3 head;  // SA's bone 8, where SA-MP hangs everything on
    float health = 0, armour = 0;
    uint32_t rgb = 0xFFFFFF;
    std::string name;
    bool paused = false;  // no sync for a while: SA-MP's hourglass
};

// /dl: a vehicle and what SA-MP writes over it.
struct VehicleNote {
    int id = 0;
    ped::Vec3 position;  // where the text stands
    std::string text;    // CP1251
    uint32_t rgb = 0xFFFFFF;
};

// How far over that bone samp.dll puts a text, by the distance to the camera: farther ones float higher.
constexpr float name_lift(float metres) { return 0.2f + 0.0475f * metres; }
constexpr float label_lift(float metres) { return 0.05f * metres; }  // a 3D text on a player, over its own offset
constexpr float bubble_lift(float metres, int lines) {
    const float more = static_cast<float>(lines - 1);
    return 0.2f + 0.02f * more + metres * (0.065f + 0.0125f * more);
}

void configure(const net::ServerInfo& server);
void reset();  // the session is over

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours

// Call as often as you like, it works once per game frame.
void update(const std::vector<PlayerView>& players, const std::vector<VehicleNote>& vehicles = {});
void clear();  // nothing on the screen until the next update

}  // namespace sampde::tags
