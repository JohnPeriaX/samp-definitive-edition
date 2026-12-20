#pragma once

#include <string>

namespace sampde {

struct Config {
    // [server]
    std::string host = "127.0.0.1";
    int port = 7777;
    std::string name = "Player";
    std::string password;

    // [boot]
    bool skip_intro = true;       // stop the Rockstar intro movie as soon as it starts
    bool autostart = true;        // start a new game right after the legal screens, no main menu
    int autostart_fallback_ms = 20000;  // if the native auto-start never fires, start it ourselves (0 = off)
    // ms after the game's UI comes up before we start the game ourselves, which skips the
    // logo animation and the main menu; -1 = leave it to the game's own auto-start
    int fast_start_ms = 300;
    bool loading_screen = true;   // our loading screen instead of the logos and the black world load

    // [game]
    bool pause_on_focus_loss = false;  // the game's own behaviour; off, the server does not wait
    int chat_font_size = 18;           // pixels at 1080p
    bool native_players = true;        // other players as the game's own player peds; off = script chars
    bool remove_buildings = true;      // RemoveBuildingForPlayer as SA-MP does it; off = the map stays whole
    std::string original_game;         // the folder of the original GTA San Andreas, for the LD_* sprites of text
                                       // draws; empty = where SA-MP's own client has it

    // [debug]
    bool debug_log = true;             // samp-de.debug.log: what the client does in detail, network figures
};

// Reads <dir>\samp-de.ini, writing a default file first if there is none. The command line may override the
// server settings: -samp-name=, -samp-host=, -samp-port=, -samp-password=. Without -samp-name= the second copy
// of the game on this PC (instance 2) plays as <name>_2, and so on.
void load_config(const std::wstring& dir, int instance = 1);
const Config& config();

// The folder of the client with its settings and logs, empty before load_config.
const std::wstring& data_dir();

}  // namespace sampde
