#pragma once

#include <cstdint>
#include <vector>

#include "game/ped.h"
#include "game/rotation.h"
#include "net/bitstream.h"

// The objects of the server: where they are, how they move and what they are attached to. Each one whose model this
// game has is an object of the game too. Game thread only.
namespace sampde::objects {

void reset();  // the session is over: they all go with the next update

using PlayerHandle = int32_t (*)(int player);  // the ped of a player here, -1 = none
void set_player_handles(PlayerHandle fn);      // for the objects attached to players

bool on_rpc(uint8_t id, net::BitStream in);  // false: not one of ours

// Creates, moves and removes them. Every frame while the scripts run, after the vehicles and the players.
void update(bool in_world);

struct Place {
    ped::Vec3 position;
    rot::Basis basis;
};
bool place(int id, Place& out);  // also for an object whose model is missing; false: the server has no such object
uintptr_t find(int id);          // CObject*, 0 = it is not in the world
// For the editor: one that is in the world, how it lies there; its place and its turn as SetObjectPos and SetObjectRot have
// them, and new ones.
bool stands(int id, Place& out);
bool turned(int id, ped::Vec3& at, ped::Vec3& degrees);
void edit(int id, const ped::Vec3& at, const ped::Vec3& degrees);
int model_of(int id);            // -1 = no such object
int id_of(uintptr_t object);     // -1 = not one of the server's
bool goes(int id);               // it moves, or hangs on something that does: who stands on it goes with it
// Those the camera does not go through, within `reach` metres.
void walls(const ped::Vec3& from, float reach, std::vector<uintptr_t>& out);
int made();                      // how many of them are in the world here
void pictured(uintptr_t object, uintptr_t actor);  // the game has just given that object this actor to draw it

struct Standing {
    int id;
    uintptr_t object;  // CObject*
};
void standing(std::vector<Standing>& out);  // those in the world that neither move nor hang on something
void hurry(bool on);  // nobody sees the frames: more of them are made and dressed in each
// One of them there is not made yet or not ready to be seen, but will be.
bool waiting_near(const ped::Vec3& p, float radius);

}  // namespace sampde::objects
