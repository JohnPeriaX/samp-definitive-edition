#pragma once

#include <cstdint>

// The keys of a fight without a gun, as in San Andreas (CPad::MeleeAttackJustDown, 0x540390): every press of the fire
// key is one blow, whether one aims or not. One who aims does the moves of the fighting style with the enter/exit key
// and blocks with the jump key. This game has put the style on the fire key of one who aims, and goes on with the blows
// for as long as it is held.
namespace sampde::fists {

// What this game's CPad::GetMeleeAttack answers.
constexpr int32_t kNothing = 0, kBlow = 1, kOfStyle = 2;
constexpr int kChainsaw = 9;

struct Keys {
    bool aim = false, jump = false, fire_held = false;  // held
    bool fire = false, enter = false;                   // they have just gone down
};

inline bool blocks(const Keys& k) { return k.aim && k.jump && !k.fire; }

inline int32_t blow(const Keys& k, int weapon, bool heavy) {
    if (k.fire) return kBlow;
    if (blocks(k)) return kNothing;
    if (k.aim && k.enter) return heavy ? kBlow : kOfStyle;  // the heavy ones have no moves of a style
    return k.fire_held && weapon == kChainsaw ? kBlow : kNothing;
}

}  // namespace sampde::fists
