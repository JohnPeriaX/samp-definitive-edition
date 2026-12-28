#pragma once

#include <cstdint>
#include <string>

#include "game/actrules.h"
#include "game/parachute.h"
#include "game/remote.h"
#include "net/messages.h"
#include "net/samp.h"

// What players do apart from walking: the weapon in their hands, the animations they play and the special actions, as
// samp.dll 0.3.7-R1 shows them on other players' peds and tells them of its own. Game thread only.
namespace sampde::acting {

bool install();
void configure(bool cj_walk);  // at the join: UsePlayerPedAnims, everybody runs like CJ

// Of one other player.
struct Act {
    struct Play {
        std::string file, name;
        net::animations::How how;
        uint64_t since = 0;  // when it was wanted; 0: nothing waits
        bool ordered = false;  // by the server: those are played in vehicles too
    };

    int32_t ped = -1;     // the ped all this is about: another one starts anew
    uint64_t packet = 0;  // the last one looked at
    Animations animations;
    Play next;            // it waits for its file
    uint64_t stopped = 0;
    int weapon_asked = -1;
    uint8_t thing = 0;
    bool phone = false, jetpack = false, hands_up = false, piss = false;
    int32_t stream = -1;  // the game's effect of kActionPiss
    parachute::Canopy canopy;
    uint64_t acted = 0;
    uint64_t leaned = 0;  // when it was told to lean out of its vehicle
    bool failed = false;
};

void order(Act& a, const net::msg::ActorAnimation& m);  // ApplyAnimation on it
void stop(Act& a, remote::Player* p);                   // ClearAnimations
// Every frame among the scripts, with its last packet: time_us tells a new one.
void on_foot(int player, Act& a, remote::Player* p, const net::FootSync& s, uint64_t time_us);
// A bullet of its own is about to be seen: that brings its gun into the hand.
void fires(Act& a, remote::Player* p, int weapon);
void in_vehicle(int player, Act& a, remote::Player* p, const net::PassengerSync* seat);  // null: it drives
void gone(int player, Act& a);  // before its ped goes

// The particles of kActionPiss, also for our own player. The number of the game's effect, -1: none.
int32_t start_stream(int32_t ped);
void stop_stream(int32_t& stream);

// For our own packets: the animation the player's ped plays, by SA-MP's number, and its special action.
void own_animation(uintptr_t me, uint16_t& id, uint16_t& flags);

}  // namespace sampde::acting
