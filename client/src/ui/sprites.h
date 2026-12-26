#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ui/txd.h"

struct ImDrawList;
struct ImVec2;

// The sprites of text draws, "dictionary:name". The game's own dictionaries (hud.txd, particle.txd...) come out of its
// files; SA's LD_* ones it keeps as Unreal textures, often four times as large. A sprite it lacks is read from the
// original GTA San Andreas if this PC has one, else the plain shapes servers build their windows from are drawn here,
// as large in their square as SA's.
namespace sampde::sprites {

// Render thread. The sprite in the rectangle a..b, multiplied by the colour (0xAABBGGRR); the uvs mirror it. False:
// not known, or not read yet.
bool draw(ImDrawList* dl, const std::string& dictionary, const std::string& name, const ImVec2& a, const ImVec2& b,
          const ImVec2& uv0, const ImVec2& uv1, uint32_t colour);

// What a picture is kept as to be shown sharp when it is stretched; null when it would gain nothing: large already, or one
// colour all over.
std::shared_ptr<const txd::Image> small_picture(txd::Image image);

// This game's own picture of a sprite (it keeps SA's sprites as Unreal textures T_<name>_BC): 1 found, 0 it has
// none, -1 not known yet (ask again later).
using GameSprite = int (*)(const std::string& name, txd::Image& out, std::string& from);

// Game thread, now and then: reads the sprites the text draws have asked for. game_file gives a file of the game by
// its path in SA's own folders, e.g. "MODELS\\PARTICLE.TXD", for its own dictionaries (particle, fronten...);
// the rest come from game_sprite, else from the original game's dictionary.
void load_wanted(std::vector<uint8_t> (*game_file)(const char* path), GameSprite game_sprite);

// The folder of the original GTA San Andreas: samp-de.ini's original_game, else where SA-MP's own client has been
// told it is (HKCU\Software\SAMP gta_sa_exe). Empty: none.
std::wstring original_game();

// Where else SA-MP's own files are ("SAMP\\SAMP.img" and so on, below it): the open.mp launcher keeps a set of its own,
// so that they are there without the original game too.
std::wstring samp_files();

}  // namespace sampde::sprites
