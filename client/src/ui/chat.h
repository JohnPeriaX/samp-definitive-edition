#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace sampde::overlay {
struct Frame;
}

// SA-MP style chat: the last lines in the top left corner and the input line (T). While that is open the mouse works in
// it: the wheel and the bar at the left go back in the lines, a click copies one, or the player's name under the mouse.
// The overlay draws it; if there is no overlay, our MAIN script draws the lines as script
// text (GXT keys SAMPC0..SAMPC9, resolved by the CText::Get hook).
namespace sampde::chat {

constexpr int kLines = 10;  // of the script text; the overlay shows as many as the player wants
constexpr uint32_t kDebugColour = 0xA9C4E4;  // SA-MP's colour for client status messages

// text is in the server code page (CP1251 for SA-MP) and may hold {RRGGBB} colour codes.
void add(uint32_t rgb, const char* text);
void say(const std::string& text, uint32_t rgb = kDebugColour);  // the client itself to the player: UTF-8, the same codes

// Chat and commands the player typed since the last call, in CP1251.
void take_typed(std::vector<std::string>& out);
void submit(const std::string& text);  // as if the player had typed it, CP1251

void open();    // the input line
bool typing();  // it is open
void set_names(std::vector<std::string> names);  // the players on the server
void note(const std::string& text);              // UTF-8, for a moment below the lines: what a key has just done to them

// Game thread, for every message the game takes from its queue. True: the game must not see it.
bool handle_message(const MSG& msg);
// The same while a dialog of the server is there, before the dialog gets it: F6 opens the input over it, as in SA-MP
// (samp.dll 0x5d891), and until that is closed the dialog gets nothing. Never T: that is a letter of what is typed there.
bool handle_over_dialog(const MSG& msg);

// Render thread.
void draw(const overlay::Frame& f);
bool has_mouse();  // the mouse is on something of the chat: a click is not for what lies under it
// As last drawn, for the tests: where the lines are, how far back the view is and can go.
struct View {
    float left = 0, top = 0, step = 0;
    int rows = 0, page = 0, back = 0, most = 0;
};
View view();

// Script text fallback: text for GXT key "SAMPC<n>", or nullptr if the key is not ours.
const wchar_t* text_for_key(const char* key);

// Script text fallback: writes the line colours into the script bridge.
void sync_colours();

}  // namespace sampde::chat
