#pragma once

#include <cstdint>

// Channel between the client and our MAIN script (mod/scm/build_scm.py): both sides
// read and write a block of SCM global variables. Game thread only.
namespace sampde::bridge {

constexpr int kBase = 12000;
constexpr int kCmd = kBase + 0;        // DLL -> SCM, reset to 0 by the script
constexpr int kSpawnX = kBase + 1;     // float
constexpr int kSpawnY = kBase + 2;     // float
constexpr int kSpawnZ = kBase + 3;     // float
constexpr int kSpawnA = kBase + 4;     // float, heading in degrees
constexpr int kSpawnSkin = kBase + 5;  // model id
constexpr int kState = kBase + 6;      // SCM -> DLL
constexpr int kMagic = kBase + 7;      // SCM -> DLL
constexpr int kColourBase = kBase + 10;  // 3 ints (r, g, b) per chat line
constexpr int kArg0 = kBase + 40;        // command arguments
constexpr int kArg1 = kBase + 41;
constexpr int kArg2 = kBase + 42;
constexpr int kPosX = kBase + 44;        // SCM -> DLL while spawned (float)
constexpr int kPosY = kBase + 45;
constexpr int kPosZ = kBase + 46;
constexpr int kPosA = kBase + 47;        // heading, degrees
constexpr int kHealth = kBase + 48;      // int
constexpr int kDecisionMaker = kBase + 49;  // SCM internal: the empty decision maker for remote players
constexpr int kVelX = kBase + 50;        // SCM -> DLL while spawned: velocity, game units per frame (float)
constexpr int kVelY = kBase + 51;
constexpr int kVelZ = kBase + 52;

// Remote players: kSlotCount blocks of kSlotSize globals in the MAIN segment, behind its first jump
// (mod/scm/build_scm.py). The DLL writes a command, the script runs it and resets kSlotCmd to 0.
constexpr int kSlotBase = 0xF1B0 / 4;
constexpr int kSlotSize = 16;
constexpr int kSlotCount = 32;
enum SlotField : int {
    kSlotCmd = 0,     // DLL -> SCM, one of kSlot* below
    kSlotSkin = 1,    // model id
    kSlotX = 2,       // target x, y, z (float)
    kSlotY = 3,
    kSlotZ = 4,
    kSlotHeading = 5, // degrees (float)
    kSlotMove = 6,    // walk command: 4 walk, 6 run, 7 sprint
    kSlotHandle = 7,  // SCM internal: the char handle
    kSlotState = 8,   // SCM -> DLL: 1 while the char exists
    kSlotPx = 9,      // SCM -> DLL: where the char is (float)
    kSlotPy = 10,
    kSlotPz = 11,
};
constexpr int32_t kSlotCreate = 1;    // create the char: skin at x, y, z facing heading
constexpr int32_t kSlotDelete = 2;
constexpr int32_t kSlotTeleport = 3;  // put it at x, y, z facing heading
constexpr int32_t kSlotWalk = 4;      // go straight to x, y, z with the move state
constexpr int32_t kSlotStop = 5;      // stop and face heading
constexpr int slot_var(int slot, int field) { return kSlotBase + slot * kSlotSize + field; }

constexpr int32_t kMagicValue = 0x53414D50;
constexpr int32_t kCmdSpawn = 1;
constexpr int32_t kCmdView = 2;
constexpr int32_t kCmdSetPos = 3;     // args: x, y, z (float)
constexpr int32_t kCmdHeading = 4;    // arg: heading (float)
constexpr int32_t kCmdCamBehind = 5;
constexpr int32_t kCmdTime = 6;       // args: hour, minute (int)
constexpr int32_t kCmdWeather = 7;    // arg: weather id (int)
constexpr int32_t kStateView = 1;
constexpr int32_t kStateSpawned = 2;

void init(uintptr_t exe_base);

// True once our MAIN script is loaded and running.
bool ready();

int32_t get(int index);
float get_float(int index);
void set(int index, int32_t value);
void set_float(int index, float value);

void request_spawn(float x, float y, float z, float heading, int skin);
void request_view();

}  // namespace sampde::bridge
