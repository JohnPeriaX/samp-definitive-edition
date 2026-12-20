#pragma once

#include <windows.h>

#include <cstdint>
#include <string>

namespace sampde::overlay {
struct Frame;
}

// The client's own window for picking a colour: a square with the shades of one hue, a strip of hues, ready colours
// and a field for the code. While it is open it takes the keyboard and the mouse from the game, like a dialog, and
// the colour in it is tried on the client's windows at once (theme::preview).
namespace sampde::palette {

struct Named {
    const char* name;  // UTF-8
    uint32_t rgb;      // 0xRRGGBB
};
// The ready colours; the settings show these names.
inline constexpr Named kReady[] = {
    {"Синий", 0x3A6FD8},   {"Голубой", 0x1F8FC4}, {"Бирюзовый", 0x178A78}, {"Фиолетовый", 0x7A56D6},
    {"Розовый", 0xC93F80}, {"Красный", 0xC23B3B}, {"Оранжевый", 0xD9772B}, {"Золотой", 0xD4A82A},
    {"Зелёный", 0x4C7C38}, {"Серый", 0x5F666F},   {"Белый", 0xE4E6EA},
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
