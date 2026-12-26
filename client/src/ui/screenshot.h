#pragma once

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

// Pictures of the game for the player's documents. F8: all that is on the screen, as SAMP\screens\sa-mp-NNN.png, like SA-MP.
// The camera among the weapons (game/photos.h): the world alone, as Gallery\galleryN.jpg, like San Andreas.
namespace sampde::screenshot {

enum class Kind { none, screen, photo };

// Any thread.
void request();         // F8
bool photograph();      // the camera has taken one; false: the last picture is still being saved
bool photographing();   // that one is not taken from the screen yet

// What makes the scene finer for a picture and puts it back again: true while it is finer (game/finescene.h).
using Finer = bool (*)(bool on, int width, int height);
void set_finer(Finer finer);

// Render thread, once a frame for each kind: a photo as the game has drawn the picture, the screen with all of ours on it.
bool due(Kind kind, int width, int height);
void take(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* picture);

}  // namespace sampde::screenshot
