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

enum class Anchor : uint8_t { Top, Centre, Bottom };  // which part of the text is at y

struct Item {
    float x = 0, y = 0;        // pixels, the text is centred on x
    Anchor anchor = Anchor::Top;
    float distance = 0;        // the farther ones are drawn first
    std::shared_ptr<const Lines> lines;
    float health = -1;         // 0..100 and above, below 0 = no bars
    float armour = 0;
    bool paused = false;       // SA-MP's hourglass before the first line: the player has paused the game
};

void publish(std::vector<Item> items);   // game thread; an empty list clears the screen
void draw(const overlay::Frame& f);      // render thread

}  // namespace sampde::labels
