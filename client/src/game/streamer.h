#pragma once

// The part of Unreal that loads the textures: step by step, each as sharp as it is seen, into a pool of a fixed size.
// Game thread only.
namespace sampde::streamer {

// While a new place is loaded behind the curtain: the textures are looked over in two frames instead of six, and more of
// them are on their way at once.
void hurry(bool on);
// The game holds the textures up whenever its map is in haste. Behind the curtain both are wanted: call this after it.
void go_on();
// The textures in sight that are not as sharp yet as they are going to be. One that lacks more than a step counts three
// times. In a town that has long been loaded there are 5 as a rule, 17 now and then.
int coarse();

// The game's pool is the same for every card, 1000 MB at the best settings: a town fills it, and walls and roads near
// the player stay blurred. A card with more to spare gives half of that. Every frame; looks every few seconds.
void fit_pool();
// Megabytes: what Windows lets the game have on the card, what it uses, how much of that are textures of the pool, and
// the pool the game chose.
int pool_for(int budget, int used, int resident, int games);

}  // namespace sampde::streamer
