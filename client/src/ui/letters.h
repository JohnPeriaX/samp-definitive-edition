#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

struct ImDrawList;

// The letters of text draws and game texts. Each is drawn from the outlines of this game's fonts at the very size,
// proportions and place it has on the screen, so it is as sharp there as a letter can be, on a 4K screen as well.
// Render thread.
namespace sampde::letters {

// The fonts for SA's font 0 gothic, 1 subtitles, 2 menu or 3 pricedown: one for everything but Cyrillic, one for that
// (the same one if it has both). The data stays where it is. Null or empty: not there yet.
void set_font(int font, const std::vector<uint8_t>* latin, const std::vector<uint8_t>* cyrillic);

// Of a letter, in heights of its font (from the lowest part of any letter to the top of the highest one). x goes to the
// right from where the letter before it ends, y up from the line the letters stand on.
struct Shape {
    float advance = 0;                               // to where the next one begins
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;            // what there is to see: empty for a space
    bool visible() const { return x1 > x0 && y1 > y0; }
};
const Shape* shape(int font, uint16_t letter);  // null: the font has not got it, or there is no font
int generation();                               // another number whenever set_font() changed something

// Puts it on the screen: x and y are pixels of where it begins on its line, kx and ky pixels for a height of the font.
// edge_x, edge_y: draw the edge round it, that many pixels wide, and not the letter.
void draw(ImDrawList* list, int font, uint16_t letter, float x, float y, float kx, float ky, uint32_t colour,
          float edge_x = 0, float edge_y = 0);

void before_frame();  // what was drawn may be thrown away now

struct Counts {
    size_t pictures = 0, pages = 0;
};
Counts counts();

}  // namespace sampde::letters
