#pragma once

struct IDXGISwapChain;
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

// Started with -dx12 the game draws with Direct3D 12. The overlay goes on drawing with 11: Windows has one that works on
// the device and the queue of a 12 (D3D11On12). Without -dx12 nothing of this is touched.
namespace sampde::dx12bridge {

bool is_dx12(IDXGISwapChain* chain);

// The game's queue is not to be had from its swap chain, it is seen when the game uses it: a frame later.
enum class State { waiting, ready, failed };
State start(IDXGISwapChain* chain, ID3D11Device** device, ID3D11DeviceContext** context);

// The picture that is shown next, to draw on; null: none. It has to be given back before it is shown, without a view of it left.
ID3D11Texture2D* picture(IDXGISwapChain* chain);
void give_back(ID3D11Texture2D*& picture, ID3D11DeviceContext* context);

}  // namespace sampde::dx12bridge
