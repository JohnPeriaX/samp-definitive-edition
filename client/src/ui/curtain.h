#pragma once

#include "ui/overlay.h"

struct ID3D11DeviceContext;
struct ID3D11Texture2D;
struct D3D11_TEXTURE2D_DESC;

// Hides a change of place. The last picture of the old one stays and goes dark while the new one is loaded behind it;
// that comes out of the dark once it is whole. A change that takes no time shows no dark at all. The server's text
// draws, the chat and the dialogs lie above it.
namespace sampde::curtain {

// Any thread.
void watch(bool on);            // there is a session: the last picture is kept, for the next change of place
void close(bool dark = false);  // from the next picture on; dark: at once, without the old place
void open();
bool closed();

// Render thread.
void keep(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* back, const D3D11_TEXTURE2D_DESC& desc, double now);
void forget();  // the pictures now are none of the world: the game's menu is open
void draw(const overlay::Frame& f);

}  // namespace sampde::curtain
