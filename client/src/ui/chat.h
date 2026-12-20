#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace sampde::overlay {
struct Frame;
}

// SA-MP style chat: the last lines in the top left corner and the input line (T).
// The overlay draws it; if there is no overlay, our MAIN script draws the lines as script
// text (GXT keys SAMPC0..SAMPC9, resolved by the CText::Get hook).
namespace sampde::chat {

constexpr int kLines = 10;  // of the script text; the overlay shows as many as the player wants
constexpr uint32_t kDebugColour = 0xA9C4E4;  // SA-MP's colour for client status messages

// text is in the server code page (CP1251 for SA-MP) and may hold {RRGGBB} colour codes.
void add(uint32_t rgb, const char* text);
void add_debug(const char* fmt, ...);
void say(const char* fmt, ...);  // a message of the client to the player, UTF-8

// Chat and commands the player typed since the last call, in CP1251.
void take_typed(std::vector<std::string>& out);
void submit(const std::string& text);  // as if the player had typed it, CP1251

void open();    // the input line
bool typing();  // it is open

// Game thread, for every message the game takes from its queue. True: the game must not see it.
bool handle_message(const MSG& msg);

// Render thread.
void draw(const overlay::Frame& f);

// Script text fallback: text for GXT key "SAMPC<n>", or nullptr if the key is not ours.
const wchar_t* text_for_key(const char* key);

// Script text fallback: writes the line colours into the script bridge.
void sync_colours();

}  // namespace sampde::chat
