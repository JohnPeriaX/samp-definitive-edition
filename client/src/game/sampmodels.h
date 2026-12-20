#pragma once

#include <cstdint>
#include <string>

// The models SA-MP adds to the game (11682 and up, 18631 and up), as models of this game: an object of one has its
// own number, its own collision - floors, walls, what bullets and the camera meet - and its own draw distance, for
// everything in the game that asks. What draws it is the Unreal side of a model of this game, its carrier, with
// SA-MP's mesh hung on it and its own hidden: see materials::apply_own. Game thread only.
// The same for the original's models this game knows but has no mesh of (pieces of land, plants of the procedural
// objects, the sea bed...): those get a number of their own, as theirs is taken (game_model).
namespace sampde::sampmodels {

bool is_one(int model);      // of SA-MP's own, or one this game has no mesh of
bool solid(int model);       // one that something can hit
int game_model(int model);   // the number the game knows it by, once prepared: its own, or the one it got
std::string model_name(int model);  // this game's name of one of its own models; empty: none, or one of ours

// waiting: its files are being read or the carrier is loading, ask again; none: SA-MP has no such model either, or
// the game did not take it.
enum class State { waiting, none, ready };

// Makes the model known to the game. From then on the game can make objects of it, without asking the streaming for
// it. The longest distance (metres) asked for counts, 0: the model's own.
State prepare(int model, float distance);

int carrier();  // the model of this game that carries them now
// An object on that carrier got no mesh: the next one is used from now on. False: there is no other one.
bool next_carrier(int failed);

}  // namespace sampde::sampmodels
