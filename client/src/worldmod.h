#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

// The world mod, Content\Paks\~mods\zzz_sampde_world_P.pak: SA-MP's script instead of the story's and no ambient
// population. It holds changed copies of two of the game's files, so it is not shipped: the client makes it on the
// player's PC from the game's own pak, the first time the game starts for a server and again when the game or the
// client's script changed. switch_world_mod (config.h) turns it on and off.
namespace sampde::worldmod {

using Bytes = std::vector<uint8_t>;

struct Places {
    std::wstring game;   // the game's pak the two files are in
    std::wstring oodle;  // the game's library they are packed with
    std::wstring mod;    // the world mod
};
Places places(const std::wstring& win64);  // from the folder of SanAndreas.exe

// For DllMain of a game started for a server, after switch_world_mod: looks whether the mod fits this game and this
// client. If not, it is made in the game's first call of GetCommandLineW, which is after the loader lock is free and
// long before the engine mounts its paks.
void prepare(HMODULE exe, HMODULE self, const std::wstring& win64);

// The steps, for tests too. `code`: the commands of the script's MAIN (client/scm/build_scm.py).
bool fresh(const Places& where, const Bytes& code);        // the mod is there and made of these
std::string make(const Places& where, const Bytes& code);  // empty: made; else what went wrong
bool patch_script(Bytes& script, const Bytes& code);       // false: not the script this client knows
int empty_streets(Bytes& popcycle);                        // no peds, no cars; how many lines changed

struct File {
    std::string name;  // "Gameface/Content/..."
    Bytes data;
};
Bytes pack(const std::vector<File>& files);  // a .pak that holds them, nothing compressed

}  // namespace sampde::worldmod
