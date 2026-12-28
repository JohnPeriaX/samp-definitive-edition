#pragma once

#include <string>

// What the player changes while playing: the settings menu (F3), function keys and the chat commands. Kept in [ui] of
// samp-de.ini. Any thread.
namespace sampde::settings {

enum class Key {
    Accent,         // 0xRRGGBB of buttons, marks and edges
    WindowOpacity,  // percent
    FontStep,       // -3..5, /fontsize
    ChatLines,      // 10..20, /pagesize
    ChatOpacity,    // percent, F7; 0 = hidden
    Timestamp,      // /timestamp
    FpsLimit,       // 0 = none, /fpslimit
    NameTags,       // over the players
    PausedSign,     // /nametagstatus
    VehicleLabels,  // /dl; off again in the next game
    HeadMove,       // /headmove
    CameraTarget,   // /ctd; off again in the next game
    MusicMessages,  // /audiomsg
    StreamVolume,   // percent
    HeliKeys,       // of a helicopter: 0 = this game's, 1 = San Andreas's
    MouseFlight,    // a plane follows the mouse while the game's key for it is held; 0 = never
    ListMemory,     // a list of the server comes back at the row it was left at
    Count
};

void load(const std::wstring& ini);
int get(Key key);
void set(Key key, int value);  // brought into its range and kept
bool toggle(Key key);          // returns its new state
void reset();                  // everything as it was delivered

}  // namespace sampde::settings
