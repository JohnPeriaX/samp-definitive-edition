#pragma once

#include <cstdint>
#include <vector>

#include "game/ped.h"
#include "net/bitstream.h"
#include "net/messages.h"

// SA-MP's editor (EditObject, EditPlayerObject, EditAttachedObject) and its choice of an object with the mouse
// (SelectObject, CancelEdit), by the rules of samp.dll 0.3.7-R1 (0x6de40..0x6f1a0, 0x69520). While the player holds the key
// it sprints with, the mouse turns the camera. Game thread only.
namespace sampde::edit {

struct Answer {
    enum class Kind : uint8_t { Object, Worn, Chosen } kind;
    int response = 0;            // Object, Worn: 0 = cancelled, 1 = saved, 2 = on the way (objects only)
    bool player_object = false;  // as the server called it
    int id = -1;                 // of the object, or the slot
    int model = 0;               // Chosen
    ped::Vec3 position, degrees;
    net::msg::AttachedObject worn;
};

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours
void leave();                                // the server has the player click text draws instead
void update(bool in_world, std::vector<Answer>& answers);  // every frame, before the objects and the worn things
void reset();

}  // namespace sampde::edit
