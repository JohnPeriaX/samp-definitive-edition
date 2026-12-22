#pragma once

#include <cstdint>
#include <string>

struct ImDrawList;
struct ImVec2;
struct ID3D11Device;
struct ID3D11DeviceContext;

// SA-MP's model previews (text draw font 5). samp.dll renders the model into a 256x256 raster of its own: the camera
// with a view window of 0.5 (53 degrees) looks along the model's -Y at its front, the only light is a white ambient
// one, the background colour clears the raster first, and the picture is drawn as a sprite tinted with the text
// draw's colour. Here the same camera, at the size the picture is shown, with this game's own models and a light of our
// own (previews.cpp says why). Only what this game has no mesh of, SA-MP's own objects, comes from the original game.
namespace sampde::previews {

// Where this game's pak and the library it is packed with are. Before the first picture.
void set_game(const std::wstring& pak, const std::wstring& oodle);

struct Look {
    int model = 0;
    float rot[3] = {};               // degrees about x, y, z, in that order
    float zoom = 1;                  // larger: farther away
    int colour1 = -1, colour2 = -1;  // a vehicle's; -1: its first ones in carcols.dat
    uint32_t back = 0;               // the background, 0xAABBGGRR
};

// Render thread. The model's picture in a..b (the uvs mirror it), tinted with colour (0xAABBGGRR). False while
// there is none: not read yet, or in neither game.
bool draw(ImDrawList* dl, const Look& look, const ImVec2& a, const ImVec2& b, const ImVec2& uv0, const ImVec2& uv1,
          uint32_t colour);

// Render thread. How many models are being read, or wait for their turn: for tests.
int waiting();

// Render thread, after the UI has been laid out and before ImGui draws it: makes the pictures asked for. Leaves the
// device's state as it found it.
void render(ID3D11Device* device, ID3D11DeviceContext* context);

}  // namespace sampde::previews
