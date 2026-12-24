#pragma once

#include <string>

namespace sampde::overlay {
struct Frame;
}

// What a radio station of a server plays, small at the bottom left as in SA-MP: "title - station".
namespace sampde::nowplaying {

void set(const std::string& title, const std::string& station);  // game thread, UTF-8; one of them empty: nothing

// Render thread.
void draw(const overlay::Frame& f);

}  // namespace sampde::nowplaying
