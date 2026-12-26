#include "ui/dx12bridge.h"

#include <windows.h>

#include <d3d11on12.h>
#include <d3d12.h>
#include <dxgi1_4.h>

#include <atomic>

#include "hooks.h"
#include "log.h"

namespace sampde::dx12bridge {
namespace {

template <typename T>
void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

template <typename T, typename From>
T* as(From* object) {
    void* out = nullptr;
    return object && SUCCEEDED(object->QueryInterface(__uuidof(T), &out)) ? static_cast<T*>(out) : nullptr;
}

ID3D12Device* device_of(IDXGISwapChain* chain) {
    void* out = nullptr;
    return SUCCEEDED(chain->GetDevice(__uuidof(ID3D12Device), &out)) ? static_cast<ID3D12Device*>(out) : nullptr;
}

using ExecuteFn = void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*, UINT, ID3D12CommandList* const*);
ExecuteFn o_execute = nullptr;
std::atomic<ID3D12Device*> g_wanted{nullptr};  // whose queue is looked for
std::atomic<ID3D12CommandQueue*> g_queue{nullptr};
ID3D11On12Device* g_on12 = nullptr;

void STDMETHODCALLTYPE hk_execute(ID3D12CommandQueue* queue, UINT count, ID3D12CommandList* const* lists) {
    ID3D12Device* const wanted = g_wanted;
    // The game has one that draws; the others copy and compute.
    if (wanted && !g_queue && queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
        void* its = nullptr;
        if (SUCCEEDED(queue->GetDevice(__uuidof(ID3D12Device), &its))) {
            static_cast<ID3D12Device*>(its)->Release();
            ID3D12CommandQueue* none = nullptr;
            if (its == wanted) {
                queue->AddRef();
                if (!g_queue.compare_exchange_strong(none, queue)) queue->Release();
            }
        }
    }
    o_execute(queue, count, lists);
}

// All queues of a device share their functions: one of our own shows where they are.
bool look_for_queue(ID3D12Device* device) {
    D3D12_COMMAND_QUEUE_DESC desc = {};
    desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    void* made = nullptr;
    if (FAILED(device->CreateCommandQueue(&desc, __uuidof(ID3D12CommandQueue), &made))) return false;
    auto* const queue = static_cast<ID3D12CommandQueue*>(made);
    void* const execute = (*reinterpret_cast<void***>(queue))[10];
    g_wanted = device;
    const bool ok = hooks::attach("ID3D12CommandQueue::ExecuteCommandLists", execute, "", reinterpret_cast<void*>(&hk_execute),
                                  reinterpret_cast<void**>(&o_execute));
    queue->Release();
    return ok;
}

}  // namespace

bool is_dx12(IDXGISwapChain* chain) {
    ID3D12Device* device = device_of(chain);
    const bool yes = device != nullptr;
    release(device);
    return yes;
}

State start(IDXGISwapChain* chain, ID3D11Device** device, ID3D11DeviceContext** context) {
    ID3D12Device* twelve = device_of(chain);
    if (!twelve) return State::failed;
    if (!g_wanted && !look_for_queue(twelve)) {
        release(twelve);
        return State::failed;
    }
    ID3D12CommandQueue* const queue = g_queue;
    if (!queue) {
        release(twelve);
        return State::waiting;
    }
    const HMODULE d3d11 = LoadLibraryW(L"d3d11.dll");
    const auto create = d3d11 ? reinterpret_cast<PFN_D3D11ON12_CREATE_DEVICE>(GetProcAddress(d3d11, "D3D11On12CreateDevice")) : nullptr;
    IUnknown* const queues[] = {queue};
    const HRESULT hr = create ? create(twelve, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, queues, 1, 0, device, context, nullptr) : E_NOINTERFACE;
    release(twelve);
    if (SUCCEEDED(hr)) g_on12 = as<ID3D11On12Device>(*device);
    if (!g_on12) {
        SLOG("overlay: no Direct3D 11 on the game's Direct3D 12 (%#lx)", hr);
        release(*context);
        release(*device);
        return State::failed;
    }
    SLOG("overlay: the game draws with Direct3D 12, the overlay with 11 on it");
    return State::ready;
}

ID3D11Texture2D* picture(IDXGISwapChain* chain) {
    IDXGISwapChain3* three = as<IDXGISwapChain3>(chain);
    if (!three || !g_on12) return nullptr;
    void *buffer = nullptr, *back = nullptr;
    const HRESULT got = three->GetBuffer(three->GetCurrentBackBufferIndex(), __uuidof(ID3D12Resource), &buffer);
    release(three);
    if (FAILED(got)) return nullptr;
    auto* resource = static_cast<ID3D12Resource*>(buffer);
    D3D11_RESOURCE_FLAGS flags = {};
    flags.BindFlags = D3D11_BIND_RENDER_TARGET;
    // Nothing is kept between frames: a buffer somebody holds would make the game's ResizeBuffers fail.
    const HRESULT hr = g_on12->CreateWrappedResource(resource, &flags, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_PRESENT, __uuidof(ID3D11Texture2D), &back);
    release(resource);
    if (FAILED(hr)) return nullptr;
    ID3D11Resource* const resources[] = {static_cast<ID3D11Texture2D*>(back)};
    g_on12->AcquireWrappedResources(resources, 1);
    return static_cast<ID3D11Texture2D*>(back);
}

void give_back(ID3D11Texture2D*& picture, ID3D11DeviceContext* context) {
    if (!picture || !g_on12) return;
    context->OMSetRenderTargets(0, nullptr, nullptr);
    ID3D11Resource* const resources[] = {picture};
    g_on12->ReleaseWrappedResources(resources, 1);
    release(picture);  // before the flush: that one lets go of what nobody holds any more
    context->Flush();
}

}  // namespace sampde::dx12bridge
