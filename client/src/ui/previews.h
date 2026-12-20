#pragma once

#include <cstdint>

struct ImDrawList;
struct ImVec2;
struct ID3D11Device;
struct ID3D11DeviceContext;

// SA-MP's model previews (text draw font 5). samp.dll renders the model into a 256x256 raster of its own: the camera
// with a view window of 0.5 (53 degrees) looks along the model's -Y at its front, the only light is a white ambient
// one, the background colour clears the raster first, and the picture is drawn as a sprite tinted with the text
// draw's colour. Here the same, at the size the picture is shown, with the models of the original GTA San Andreas.
namespace sampde::previews {

struct Look {
    int model = 0;
    float rot[3] = {};               // degrees about x, y, z, in that order
    float zoom = 1;                  // larger: farther away
    int colour1 = -1, colour2 = -1;  // a vehicle's; -1: its first ones in carcols.dat
    uint32_t back = 0;               // the background, 0xAABBGGRR
};

// Render thread. The model's picture in a..b (the uvs mirror it), tinted with colour (0xAABBGGRR). False while
// there is none: not read yet, or not in the original game.
bool draw(ImDrawList* dl, const Look& look, const ImVec2& a, const ImVec2& b, const ImVec2& uv0, const ImVec2& uv1,
          uint32_t colour);

// Render thread, after the UI has been laid out and before ImGui draws it: makes the pictures asked for. Leaves the
// device's state as it found it.
void render(ID3D11Device* device, ID3D11DeviceContext* context);

}  // namespace sampde::previews
