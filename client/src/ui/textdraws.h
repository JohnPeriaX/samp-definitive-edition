#pragma once

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace sampde::overlay {
struct Frame;
}

// SA-MP text draws and game texts, drawn like SA does with the game's own fonts (see safont), and the mouse
// selection of text draws (SelectTextDraw).
namespace sampde::textdraws {

// A text draw as the server sends it (ShowTextDraw). Positions and sizes in SA-MP's 640x448 units.
struct Def {
    bool box = false, proportional = true;
    uint8_t align = 1;  // 1 = left, 2 = centre, 3 = right
    float letter_w = 0.48f, letter_h = 1.12f;
    uint32_t letter_colour = 0xFFE1E1E1;  // 0xAABBGGRR, like the next two
    float size_x = 1280, size_y = 1280;
    uint32_t box_colour = 0x80808080;
    uint8_t shadow = 2, outline = 0;
    uint32_t back_colour = 0xAA000000;
    uint8_t font = 1;  // 0..3 letters, 4 a sprite ("txd:name"), 5 a model
    bool selectable = false;
    float x = 0, y = 0;
    uint16_t model = 0;
    float rot[3] = {};               // font 5: the model's turn about x, y, z in degrees
    float zoom = 1;                  // font 5: larger is farther away
    int colour1 = -1, colour2 = -1;  // font 5: a vehicle's colours, -1 its own
    std::string text;  // CP1251
};

constexpr uint16_t kCancel = 0xFFFF;  // the click answer when the player leaves the selection

// Game thread.
void show(uint16_t id, const Def& def);
void hide(uint16_t id);
void set_text(uint16_t id, const std::string& text);
void game_text(int style, int ms, const std::string& text);  // SA-MP's styles 0..6 and those of fixes.inc to 15
void select(bool on, uint32_t hover_colour);                 // hover colour 0xAABBGGRR
bool selecting();
void take_clicks(std::vector<uint16_t>& out);
void clear();  // the session ended
bool handle_message(const MSG& msg);  // true: the game must not see it

// Render thread.
void before_frame();
void draw(const overlay::Frame& f);

}  // namespace sampde::textdraws
