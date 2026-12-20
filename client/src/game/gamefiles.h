#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Files of the installed game, out of its paks.
namespace sampde::gamefiles {

// A whole file of SA's own data (Content/OriginalData/GTASA), e.g. "MODELS\\FONTS.TXD", through the game's file
// manager; empty when it is not there. Game thread, once the game runs.
std::vector<uint8_t> read(const char* path);

// A whole file below Gameface/Content, e.g. "Common/Fonts/PRICEDOWN.ufont", through the engine; empty when it is not
// there. Any thread, once the engine draws.
std::vector<uint8_t> content(const std::string& path);
std::vector<uint8_t> content_if_there(const std::string& path);  // the same, without a log line when it is not there
void free_memory(void* memory);  // FMemory::Free, for what Unreal allocated (left when it is not the function we know)

// SA's font metrics (DATA\\FONTS.DAT as the game has loaded it): 0xd2 bytes for each of its two fonts. False while
// they do not look loaded.
bool font_metrics(uint8_t (&out)[2][0xd2]);

}  // namespace sampde::gamefiles
