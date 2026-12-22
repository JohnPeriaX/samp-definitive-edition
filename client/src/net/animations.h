#pragma once

#include <cstdint>
#include <string>

// SA-MP's numbers of animations, as the on foot packet carries them: which one a player plays and how. Pure rules of
// samp.dll 0.3.7-R1, see net/animation_names.h for the list.
namespace sampde::net::animations {

inline constexpr int kLast = 1812;

const char* name(int id);  // "FILE:NAME", null for a number that is none

int find(const char* file, const char* name);  // 0: SA-MP has no number for it (0x98790 says 65535 then)

// The game knows an animation by a key made of its name alone (CKeyGen::GetUppercaseKey), so what it plays by itself
// goes by the first number with that name, in whatever file (0x98970). 0: none.
uint32_t key(const char* name);
int find(uint32_t key);

// The flags that go with the number.
struct How {
    float delta = 4.0f;  // blends in at this rate
    bool loop = false, lock_x = false, lock_y = false, freeze = false;
    int time = 0;        // ms: only its sign travels, 1 for anything above 0
};
inline constexpr uint16_t kByTheGame = 0x8000;  // nobody ordered it, the game plays it by itself: for the server only
uint16_t pack(const How& how);                  // 0xa8e90
uint16_t pack_own(float blend);                 // 0xa8f40
How unpack(uint16_t flags);                     // 0xa9070

}  // namespace sampde::net::animations
