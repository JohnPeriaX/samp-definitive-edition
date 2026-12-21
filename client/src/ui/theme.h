#pragma once

#include <imgui.h>

#include <cstdint>
#include <string>

// The look of our windows: dark, with one colour for what is chosen. The player picks that colour (settings).
namespace sampde::theme {

constexpr ImU32 kWhite = IM_COL32(255, 255, 255, 255);
constexpr ImU32 kGrey = IM_COL32(160, 164, 171, 255);  // names of columns and figures

ImU32 accent();        // under text: the main button, selected text
ImU32 on_accent();     // text on it, black or white
ImU32 accent_light();  // thin marks and edges
void preview(int rgb);  // an accent to try, until -1 comes

ImU32 solid(uint32_t rgb);  // 0xRRGGBB
uint32_t mix(uint32_t rgb, uint32_t with, float part);
ImU32 fade(ImU32 colour, float alpha);

// 0..1 in, 0..1 out: quick at first, calm at the end.
float ease(float t);
// Moves a value towards its goal, the same at every frame rate. rate: per second.
float glide(float value, float goal, float rate, float dt);

// A window: rounded corners, a soft shadow around it, a thin light edge.
void panel(ImDrawList* list, const ImVec2& a, const ImVec2& b, float radius, float scale, float alpha);

struct ButtonLook {
    ImFont* font = nullptr;
    float radius = 0, alpha = 1;
    bool main = false;  // the one with the colour
    bool live = true;   // the mouse can use it
    bool lit = false;   // it was chosen, the window is about to go
};
bool button(ImDrawList* list, const ImVec2& a, const ImVec2& b, const char* label, const ButtonLook& look);  // true: clicked

float width(ImFont* font, float size, const std::string& text);
// The top of a line of this font whose capitals are centred on y, whatever the font's own metrics are.
float top_of(ImFont* font, float size, float y);

}  // namespace sampde::theme
