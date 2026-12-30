#pragma once

#include <cstdint>

// 100 is all the health a player has, as in San Andreas. This game gives everybody 125, and more with every heal: somebody
// with 100 had a bar that was never full and got longer and emptier by the hour. Now the bar of 100 is full and as long as
// that of a full armour, as in the original; it grows for who has more.
namespace sampde::healthbar {

struct Bar {
    uint8_t full;  // the health that fills it
    float length;  // 1000 = the longest the game draws; a full armour has 666.7
};
Bar bar_of(float health);

bool install();
void update();  // every frame

}  // namespace sampde::healthbar
