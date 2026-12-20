#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

// F8: the picture as it is on the screen, as SAMP\screens\sa-mp-NNN.png among the player's documents, like SA-MP.
namespace sampde::screenshot {

void request();  // any thread

// Render thread, with the finished picture.
bool wanted();
void take(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* picture);

}  // namespace sampde::screenshot
