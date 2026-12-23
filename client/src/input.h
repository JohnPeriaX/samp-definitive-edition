#pragma once

#include <cstdint>

// Keyboard keys SA-MP watches itself, next to the game's own controls. Game thread only.
namespace sampde::input {

// False while the chat or a dialog has the keyboard, or another window is in front.
bool down(int virtual_key);

// Bits of SA-MP's key word that only scripts of servers use: the action and submission keys, the number pad.
uint16_t extra_keys(bool in_vehicle);

// SA's second keys for walking and steering, -128..128 like its stick.
struct Arrows {
    int16_t left_right = 0, up_down = 0;
};
Arrows arrows();
uint8_t extra_key();  // SA-MP's additional key: 1 = Y, 2 = N, 3 = H, 0 = none of them

}  // namespace sampde::input
