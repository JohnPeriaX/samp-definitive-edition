#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ui/txd.h"

struct ImDrawList;

// Text the way SA's CFont lays it out, by SA's letter widths (fonts.dat), in the faces this game draws SA's fonts with
// (see letters.h; SA's pictures of its fonts, fonts.txd, for a letter a face lacks): text draws and game texts.
// The sprites of hud.txd come along for text draws like "hud:radar_burgerShot".
namespace sampde::safont {

// Any thread: SA's widths and this game's fonts.txd and hud.txd. BGRA8 fonts get smaller levels made by the GPU. A
// russified fonts.dat (see russified) gives the letters SA-MP's Russian servers write with their RusToGame codes the
// widths of those fonts.
void set_assets(const uint8_t (&metrics)[2][0xd2], std::vector<txd::Image> fonts, std::vector<txd::Image> hud);
bool have_assets();

// DATA\FONTS.DAT as the game reads it: 208 widths of each font, its space for the sub fonts and its width of fixed
// width text. False when it has no widths.
bool parse_metrics(const uint8_t* data, size_t size, uint8_t (&out)[2][0xd2]);

// SA's own fonts.dat, kept here for a PC without the original game.
void original_metrics(uint8_t (&out)[2][0xd2]);

// Whether the fonts have Cyrillic letters where SA's have accented Latin ones (SanLtd's translation and the like): in
// SA's own fonts the first four of them (A grave, acute, circumflex, umlaut) are as wide as an A.
bool russified(const uint8_t (&metrics)[2][0xd2]);

// Render thread: makes the textures on the first call after set_assets. False until the fonts are there.
bool ready();

struct Rect {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    bool contains(float x, float y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

enum Align : uint8_t { kLeft = 1, kCentre = 2, kRight = 3 };

struct Style {
    int font = 1;                     // 0 gothic, 1 subtitles, 2 menu, 3 pricedown
    float scale_x = 1, scale_y = 1;   // CFont's scale in pixels: letter width × (width / 640), letter height ×
                                      // (height / 448) / 2
    bool proportional = true;
    Align align = kLeft;
    float wrap = 0;                   // CFont's, pixels of the screen. Left: the right edge of the lines; right: their
                                      // left edge; centre: their width
    uint32_t colour = 0xFFFFFFFF;     // 0xAABBGGRR, like ImGui's
    int outline = 0;                  // CFont's edge: added to the width of every letter
    float outline_x = 0, outline_y = 0;  // pixels
    float shadow_x = 0, shadow_y = 0;    // pixels, when there is no outline
    uint32_t back_colour = 0xFF000000;   // of the outline and the shadow
    bool box = false;
    uint32_t box_colour = 0;
    float margin_x = 0, margin_y = 0;    // of the box, pixels
};

// The game puts sprites and boxes on the screen at once, but keeps letters in a buffer of 512 bytes until it is full,
// a text of the other font texture comes or the frame ends. So a text lies over sprites that come after it, and
// servers have built their logos by what they saw.
class Queue {
public:
    // `text` (CP1251 with SA's ~r~ ~n~ ~h~ ~k~ codes) at x, y: pixels, the top of the first line, the line's left end,
    // middle or right end by the alignment.
    void text(ImDrawList* dl, float x, float y, const std::string& text, const Style& s);
    void flush(ImDrawList* dl);

private:
    struct Run {  // one pass over one line
        std::string text;
        float x = 0, y = 0;
        Style style;
        uint32_t colour = 0;
        bool shade = false;
        float edge_x = 0, edge_y = 0;  // more than 0: only the edge round the letters, pixels
    };
    void take_room(ImDrawList* dl, size_t length);
    void add(ImDrawList* dl, Run run);
    std::vector<Run> runs_;
    size_t bytes_ = 0;
    int texture_ = -1;
};
Rect measure(float x, float y, const std::string& text, const Style& s);  // its box, whether it has one or not
float width(const std::string& text, const Style& s);  // of the whole text in one line, pixels

// A sprite of hud.txd by its name, any case; `picture`: what it is made of when it is one to be made sharp (see sprites.h). Null when
// there is no such sprite. Render thread.
void* hud_sprite(const std::string& name, std::shared_ptr<const txd::Image>& picture);

// SA's colours for ~r~ and the others, 0xAABBGGRR with full alpha; 0 for an unknown letter.
uint32_t token_colour(char letter);

}  // namespace sampde::safont
