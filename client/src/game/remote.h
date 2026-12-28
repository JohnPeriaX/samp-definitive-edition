#pragma once

#include <cstdint>
#include <vector>

#include "game/gunvoice.h"
#include "game/mounted.h"
#include "game/poses.h"
#include "net/samp.h"

// Other players as the game's own player peds. Each one goes through CPlayerPed::ProcessControl with the
// keys, the stick and the camera its owner sent in place of the local controls, so walking, running,
// jumping and crouching are the game's own. Its position follows the sync through the ped's speed. The same
// for the vehicle one of them drives: CVehicle::ProcessControl gets the keys of its driver.
namespace sampde::remote {

struct Player;

// Hooks the player control of the game. False: something does not fit, no native players then.
bool install();
bool available();
float local_throttle();
float local_brake();

// These five only while the scripts run (online::script_tick).
Player* create(int skin, float x, float y, float z, float heading);  // degrees; null = it did not work now
void destroy(Player* p);
bool set_skin(Player* p, int skin);  // the model must be loaded; false: the game failed on it, the ped is broken
void set_area(Player* p, int area);  // interior id
void kill(Player* p);                // its owner died: the game plays the death, create a new one for the respawn

bool alive(const Player* p);   // false: the game has removed the ped
bool dead(const Player* p);    // kill() was called
bool broken(const Player* p);  // the game's code failed on its ped: make a new one
uintptr_t ped(const Player* p);
void peds(std::vector<uintptr_t>& out);  // those of all players that have one now
void sync(Player* p, const net::FootSync& s, uint64_t received_us);
void sync(Player* p, const net::CarSync& s, uint64_t received_us);        // it drives
void sync(Player* p, const net::PassengerSync& s, uint64_t received_us);  // it sits in a vehicle
void set_busy(Player* p, bool busy);  // a task of the game moves it (getting in or out): hands off
bool busy(const Player* p);
// How it aims (packet 203): its camera is in place of ours while the game controls it, and its skills with weapons.
void aim(Player* p, const net::AimSync& a, uint64_t received_us);
void set_skill(Player* p, int skill, int level);  // WEAPONSKILL_*, 0..999
void set_pose(Player* p, poses::Pose pose);
bool plays(uintptr_t ped);  // it is the ped of one of these players
bool somebody_acts();       // the game runs the turn of one of them, or of its vehicle
gunvoice::Gun* gun(uintptr_t ped);  // when its shots are heard, null: it is not
// Its owner has fired (shots.cpp): runs `fire` with its camera and its skills with weapons in place of ours. False:
// there is no ped to fire with, or the game's code failed on it.
bool as_shooter(Player* p, void (*fire)(uintptr_t ped, void* context), void* context);
bool may_fall(uintptr_t ped);  // false: one of these whose owner stands on something, whatever is there in this game
// One of these goes with what it stands on, see surfing.h: with the thing of that number (net::Surf), 0 = with none. It is
// put there in every frame, and nothing it meets on the way touches it.
int carried(uintptr_t ped);
void carry();  // the game has moved everything: to their places with them
const uint16_t* running_keys();  // of the one whose vehicle the game's code runs for right now, null: for none of theirs
const mounted::Driver* running_driver();

// What the local player holds down in this frame, for our own sync. Empty while the game stands still.
struct LocalInput {
    uint16_t keys = 0;  // in a vehicle the bits have other meanings, see SA-MP's GetPlayerKeys
    int16_t left_right = 0, up_down = 0;
    bool ducking = false;
    bool off = false;  // the controls are off: the server hears of the keys, nothing here acts on them
};
LocalInput local_input();
void hold_back(uint16_t keys);  // SA-MP's keys on foot that do nothing for the local player: sprint, jump, crouch

}  // namespace sampde::remote
