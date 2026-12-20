#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Files of the original GTA San Andreas, the way that game runs them: its Mod Loader (modloader\<mod>\...) puts a
// mod's file in place of the game's own file of the same name. A SA-MP player's fonts, HUD and sprites come from
// there: often a russified, sharper fonts.txd.
namespace sampde::classic {

// `relative` like "models\\fonts.txd": the winning mod's file of that name, else the game's own. Empty when neither
// is there or it is bigger than `most`. `source` gets the file's path, for the log. Any thread.
std::vector<uint8_t> file(const std::string& relative, std::string* source = nullptr, size_t most = 64u << 20);

}  // namespace sampde::classic
