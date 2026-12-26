#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

// F8: the picture as it is on the screen, as SAMP\screens\sa-mp-NNN.png among the player's documents, like SA-MP.
namespace sampde::screenshot {

void request();  // any thread

// What makes the scene finer for a picture and puts it back again: true while it is finer (game/finescene.h).
using Finer = bool (*)(bool on, int width, int height);
void set_finer(Finer finer);

// Render thread, once a frame with the finished picture: whether to take it now.
bool due(int width, int height);
void take(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* picture);

}  // namespace sampde::screenshot
