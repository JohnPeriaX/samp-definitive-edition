#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

#include "lang.h"

namespace sampde::overlay {
struct Frame;
}

// The client's own window for picking a colour: a square with the shades of one hue, a strip of hues, ready colours
// and a field for the code. While it is open it takes the keyboard and the mouse from the game, like a dialog, and
// the colour in it is tried on the client's windows at once (theme::preview).
namespace sampde::palette {

struct Named {
    lang::Id name;
    uint32_t rgb;  // 0xRRGGBB
};
// The ready colours; the settings show these names.
inline constexpr Named kReady[] = {
    {lang::Id::colour_blue, 0x3A6FD8},   {lang::Id::colour_sky, 0x1F8FC4},    {lang::Id::colour_teal, 0x178A78},
    {lang::Id::colour_violet, 0x7A56D6}, {lang::Id::colour_pink, 0xC93F80},   {lang::Id::colour_red, 0xC23B3B},
    {lang::Id::colour_orange, 0xD9772B}, {lang::Id::colour_gold, 0xD4A82A},   {lang::Id::colour_green, 0x4C7C38},
    {lang::Id::colour_grey, 0x5F666F},   {lang::Id::colour_white, 0xE4E6EA},
};

struct Result {
    bool chosen = false;  // false: back, nothing changes
    uint32_t rgb = 0;
};

// Game thread. title: UTF-8.
void open(uint32_t rgb, const std::string& title);
void close();  // without a result, e.g. when the server shows a dialog
bool is_open();
// Also true for a moment after it closed: the next window of a menu finds the mouse where it was.
bool wants_pointer();
bool take_result(Result& out);  // once for every time it is closed by the player
// Every message the game takes from its queue. True: the game must not see it (every key while it is open).
bool handle_message(const MSG& msg);

// Render thread.
void draw(const overlay::Frame& f);

}  // namespace sampde::palette
