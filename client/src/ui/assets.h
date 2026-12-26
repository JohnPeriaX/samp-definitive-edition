#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ui/txd.h"

// Pictures and fonts out of the installed game, so that our UI looks like the rest of it and none of the game's art
// has to come with the client.
namespace sampde::assets {

// Reads a file of the game's archives by its path below Gameface/Content, e.g. "Common/Fonts/PRICEDOWN.ufont".
// Empty when it is not there. Called on the render thread and on threads of our own.
using Reader = std::vector<uint8_t> (*)(const std::string& path);
void set_reader(Reader reader);  // before the first frame

std::vector<uint8_t> read(const std::string& path);

// A cooked texture by its path without an extension. False: it is not there or in a format we do not show.
bool picture(const std::string& path, txd::Image& out);

}  // namespace sampde::assets
