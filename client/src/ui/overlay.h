#pragma once

#include <windows.h>

#include "ui/txd.h"

struct ImDrawList;
struct ImFont;
struct ID3D11Device;
struct ID3D11ShaderResourceView;

// Draws our UI over the game: hooks IDXGISwapChain::Present and renders with Dear ImGui.
namespace sampde::overlay {

struct Fonts {
    ImFont* chat = nullptr;   // Arial Bold like SA-MP's: the chat, names over heads
    ImFont* list = nullptr;   // the same, 20/18 as large: the rows of SA-MP's list dialogs
    ImFont* text = nullptr;   // Segoe UI Semibold, the face of Windows: dialogs
    ImFont* title = nullptr;  // the same, larger
    ImFont* figure = nullptr;  // the same, for the one large number of a tile: digits, comma and dash only
};

// What a UI part gets to draw with. Only valid during the draw call, on the render thread.
struct Frame {
    ImDrawList* draw = nullptr;
    float width = 0, height = 0;
    float scale = 1;            // height / 1080
    float ui = 1;               // the same with the text size the player has set
    Fonts font;
    double time = 0;            // seconds, monotonic
    float dt = 0;               // seconds since the last frame
    bool game_visible = false;  // the game's own picture is not black (only sampled while loading)
};

struct Texture {
    ID3D11ShaderResourceView* view = nullptr;
    int width = 0, height = 0;
};

// Call on the game thread once the game runs its message loop.
bool install(HMODULE self);

// True once frames are being drawn; until then callers use their fallbacks.
bool active();

// The game's Direct3D device the overlay draws with, nullptr before the first frame. Render thread.
ID3D11Device* device();

// False while the game's own menu is on the screen: then nothing of ours is drawn over it or takes its input.
void set_hud_visible(bool visible);
bool hud_visible();

// Of the card the game draws with, in megabytes: what Windows lets the game have there, and what it uses. 0, 0: not
// known, or a card without memory of its own. Any thread.
struct VideoMemory {
    int budget = 0, used = 0;
};
VideoMemory video_memory();

// Glyph rasterizer flags (ImGuiFreeTypeBuilderFlags); call before the first frame.
void set_font_flags(unsigned flags);

// From now on the fonts have the letters of every language's own name, for a list of them. Any thread.
void name_every_language();

// Render thread only: an image embedded as RCDATA (PNG or JPEG).
Texture load_texture(int resource_id);
// Render thread only: a texture of the game's own .txd files.
// shrinks: it is shown much smaller than it is and has to stay smooth.
Texture create_texture(const txd::Image& image, bool shrinks = false);
void free_texture(Texture& texture);
// Render thread only: other pixels (BGRA, rows without gaps) for a part of a BGRA8 texture made without `shrinks`.
void update_texture(const Texture& texture, int x, int y, int width, int height, const uint8_t* pixels);

}  // namespace sampde::overlay
