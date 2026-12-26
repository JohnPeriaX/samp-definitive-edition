#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

// F8: the picture as it is on the screen, as SAMP\screens\sa-mp-NNN.png among the player's documents, like SA-MP.
// The camera's photo (weapon 43) goes to camera-NNN.png in the same folder.
namespace sampde::screenshot {

void request(bool camera = false);  // any thread; camera = the photo taken with the camera

// Render thread, with the finished picture.
bool wanted();
void take(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* picture);

}  // namespace sampde::screenshot
