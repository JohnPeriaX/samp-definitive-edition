#pragma once

#include <cstdint>

#include "game/actrules.h"
#include "net/bitstream.h"
#include "net/messages.h"
#include "net/samp.h"

// What the server orders this client's own player: health, armour, weapons, money, skin, interior, speed,
// animations, special actions, drunkenness, the wanted level, sounds and explosions. Most of it are script
// commands of the game, so the orders wait for the scripts' turn in the frame. Game thread only.
namespace sampde::orders {

void reset();  // the session is over

bool on_event(const net::GameEvent& e);      // false: not an order
bool on_rpc(uint8_t id, net::BitStream in);  // the same for the World RPCs

// Every frame among the scripts. in_world: the player is spawned; spawning: the world's script is about to do it.
void run(bool in_world, bool spawning);

int32_t drunk_level();      // SA-MP's, for the stats the server gets: it falls by one every frame
acting::Doing doing();      // the special actions the server has us do and that still go on, for our sync

// Exactly where the server says, as SA-MP (samp.dll 0.3.7-R1 0x9a680): the script command for it adds a metre, from
// which the player fell, and the fall broke off the animation the server had it play there.
void stand_at(float x, float y, float z);
void turn_to(float degrees);

// While the player chooses its class it stands there as the one it would be.
void hold_still();  // the game has just put it back after a death
void show_class(int skin);

void play_sound(int sound);  // one of SA's, where the player is
void menu_sound(int sound);  // one of its menus: 1 select, 2 back, 3 highlight, 4 error

// For any ped by its handle, also the ones of other players.
void animate(int32_t ped, const net::msg::ActorAnimation& a);
void stop_animation(int32_t ped);
void set_fighting_style(int32_t ped, int style);
void start_stats();                    // what a player has before the server says something
void set_skill(int skill, int level);  // our own player: WEAPONSKILL_*, 0..999
void spawn(const net::SpawnInfo& s);   // SA-MP's: no weapons but the ones of the spawn info. What comes later waits for it
void zone_names(bool on);              // EnableZoneNames
void kill(int32_t ped);  // another player died: play its death

// The server hid the interior entrances: a shop script the server did not set goes away.
void clear_shop_without_entrances();

}  // namespace sampde::orders
