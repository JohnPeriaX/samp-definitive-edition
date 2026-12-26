#pragma once

#include <windows.h>

struct IDXGISwapChain;
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11Texture2D;

namespace sampde::dx12bridge {

// Hooks command submission and returns a DX12 swap chain's Present entry for the overlay to hook.
void* install();
bool is_dx12(IDXGISwapChain* chain);
bool initialise(IDXGISwapChain* chain, ID3D11Device** device, ID3D11DeviceContext** context);
ID3D11Texture2D* acquire(IDXGISwapChain* chain);
void release(ID3D11Texture2D* back, ID3D11DeviceContext* context);

}  // namespace sampde::dx12bridge
