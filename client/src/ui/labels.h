#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ui/text.h"

namespace sampde::overlay {
struct Frame;
}

// Text that belongs to a place in the world: name tags with their bars, 3D text labels and chat bubbles.
// The game thread says where each one is on the screen, the overlay draws them.
namespace sampde::labels {

using Lines = std::vector<text::Rich>;

// Splits and parses a server text once; keep the result for as long as the text stays the same.
std::shared_ptr<const Lines> prepare(const std::string& server_text, uint32_t rgb);

// How the text stands on its point: 3D texts and bubbles begin there, a name tag ends 17 pixels below it, with the
// bars right under the letters.
enum class Anchor : uint8_t { Top, Tag };

struct Item {
    float x = 0, y = 0;        // pixels, the text is centred on x
    Anchor anchor = Anchor::Top;
    float alpha = 1;           // of the colour given with the text; a 3D text that is not solid has no black edge
    float distance = 0;        // the farther ones are drawn first
    std::shared_ptr<const Lines> lines;
    float health = -1;         // of a tag: 0..100 and above, below 0 = no bars
    float armour = 0;
    bool paused = false;       // SA-MP's hourglass before the first line: the player has paused the game
};

void publish(std::vector<Item> items);   // game thread; an empty list clears the screen
void draw(const overlay::Frame& f);      // render thread

}  // namespace sampde::labels
