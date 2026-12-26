#include "ui/dx12bridge.h"

#include <d3d11on12.h>
#include <d3d12.h>
#include <dxgi1_4.h>

#include <atomic>
#include <mutex>
#include <vector>

#include "hooks.h"
#include "log.h"

namespace sampde::dx12bridge {
namespace {

template <typename T> void release_com(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

using ExecuteFn = void(STDMETHODCALLTYPE*)(ID3D12CommandQueue*, UINT, ID3D12CommandList* const*);
ExecuteFn o_execute = nullptr;
using CreateSwapChainFn = HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory*, IUnknown*, DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**);
using CreateSwapChainForHwndFn = HRESULT(STDMETHODCALLTYPE*)(IDXGIFactory2*, IUnknown*, HWND, const DXGI_SWAP_CHAIN_DESC1*,
                                                             const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*, IDXGIOutput*, IDXGISwapChain1**);
CreateSwapChainFn o_create_swap_chain = nullptr;
CreateSwapChainForHwndFn o_create_swap_chain_for_hwnd = nullptr;
std::mutex g_queue_mutex;
std::atomic<ID3D12CommandQueue*> g_last_queue{nullptr};
std::vector<ID3D12CommandQueue*> g_queues;
struct Binding { IUnknown* chain; ID3D12CommandQueue* queue; };
std::vector<Binding> g_bindings;
ID3D11On12Device* g_interop = nullptr;

void STDMETHODCALLTYPE hk_execute(ID3D12CommandQueue* queue, UINT count, ID3D12CommandList* const* lists) {
    if (g_last_queue.load(std::memory_order_relaxed) != queue && queue->GetDesc().Type == D3D12_COMMAND_LIST_TYPE_DIRECT) {
        std::lock_guard<std::mutex> lock(g_queue_mutex);
        bool seen = false;
        for (ID3D12CommandQueue* known : g_queues) seen |= known == queue;
        if (!seen && g_queues.size() < 32) {
            queue->AddRef();
            g_queues.push_back(queue);
        }
        g_last_queue.store(queue, std::memory_order_relaxed);
    }
    o_execute(queue, count, lists);
}

void bind_queue(IUnknown* chain, IUnknown* object) {
    if (!chain || !object) return;
    ID3D12CommandQueue* queue = nullptr;
    IUnknown* identity = nullptr;
    if (FAILED(object->QueryInterface(__uuidof(ID3D12CommandQueue), reinterpret_cast<void**>(&queue)))) return;
    if (queue->GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT ||
        FAILED(chain->QueryInterface(__uuidof(IUnknown), reinterpret_cast<void**>(&identity)))) {
        queue->Release();
        return;
    }
    identity->Release();
    std::lock_guard<std::mutex> lock(g_queue_mutex);
    for (Binding& binding : g_bindings) {
        if (binding.chain == identity) {
            release_com(binding.queue);
            binding.queue = queue;
            return;
        }
    }
    if (g_bindings.size() < 32) g_bindings.push_back({identity, queue});
    else queue->Release();
}

HRESULT STDMETHODCALLTYPE hk_create_swap_chain(IDXGIFactory* factory, IUnknown* device, DXGI_SWAP_CHAIN_DESC* desc,
                                                 IDXGISwapChain** chain) {
    const HRESULT hr = o_create_swap_chain(factory, device, desc, chain);
    if (SUCCEEDED(hr) && chain) bind_queue(*chain, device);
    return hr;
}

HRESULT STDMETHODCALLTYPE hk_create_swap_chain_for_hwnd(IDXGIFactory2* factory, IUnknown* device, HWND wnd,
                                                          const DXGI_SWAP_CHAIN_DESC1* desc,
                                                          const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fullscreen,
                                                          IDXGIOutput* output, IDXGISwapChain1** chain) {
    const HRESULT hr = o_create_swap_chain_for_hwnd(factory, device, wnd, desc, fullscreen, output, chain);
    if (SUCCEEDED(hr) && chain) bind_queue(*chain, device);
    return hr;
}

bool same_device(ID3D12CommandQueue* queue, ID3D12Device* device) {
    ID3D12Device* from_queue = nullptr;
    const bool same = SUCCEEDED(queue->GetDevice(__uuidof(ID3D12Device), reinterpret_cast<void**>(&from_queue))) &&
                      from_queue == device;
    release_com(from_queue);
    return same;
}

}  // namespace

void* install() {
    const HMODULE d3d12 = LoadLibraryW(L"d3d12.dll");
    const HMODULE dxgi = LoadLibraryW(L"dxgi.dll");
    const auto create_device = d3d12 ? reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(GetProcAddress(d3d12, "D3D12CreateDevice")) : nullptr;
    using CreateFactoryFn = HRESULT(WINAPI*)(REFIID, void**);
    const auto create_factory = dxgi ? reinterpret_cast<CreateFactoryFn>(GetProcAddress(dxgi, "CreateDXGIFactory1")) : nullptr;
    if (!create_device || !create_factory) return nullptr;
    ID3D12Device* device = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    IDXGIFactory2* factory = nullptr;
    IDXGISwapChain1* chain = nullptr;
    HWND wnd = nullptr;
    void* present = nullptr;
    D3D12_COMMAND_QUEUE_DESC q = {};
    q.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (SUCCEEDED(create_device(nullptr, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void**>(&device))) &&
        SUCCEEDED(device->CreateCommandQueue(&q, __uuidof(ID3D12CommandQueue), reinterpret_cast<void**>(&queue))) &&
        SUCCEEDED(create_factory(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&factory)))) {
        void* execute = (*reinterpret_cast<void***>(queue))[10];
        if (hooks::attach("D3D12 command submission", execute, "", reinterpret_cast<void*>(&hk_execute),
                          reinterpret_cast<void**>(&o_execute))) {
            wnd = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 8, 8, nullptr, nullptr, nullptr, nullptr);
            DXGI_SWAP_CHAIN_DESC1 d = {};
            d.Width = d.Height = 8;
            d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            d.SampleDesc.Count = 1;
            d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            d.BufferCount = 2;
            d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            if (wnd && SUCCEEDED(factory->CreateSwapChainForHwnd(queue, wnd, &d, nullptr, nullptr, &chain))) {
                present = (*reinterpret_cast<void***>(chain))[8];
                void* legacy = (*reinterpret_cast<void***>(factory))[10];
                void* for_hwnd = (*reinterpret_cast<void***>(factory))[15];
                hooks::attach("DXGI CreateSwapChain", legacy, "", reinterpret_cast<void*>(&hk_create_swap_chain),
                              reinterpret_cast<void**>(&o_create_swap_chain));
                hooks::attach("DXGI CreateSwapChainForHwnd", for_hwnd, "", reinterpret_cast<void*>(&hk_create_swap_chain_for_hwnd),
                              reinterpret_cast<void**>(&o_create_swap_chain_for_hwnd));
            }
        }
    }
    release_com(chain);
    release_com(factory);
    release_com(queue);
    release_com(device);
    if (wnd) DestroyWindow(wnd);
    if (!present) SLOG("overlay: DX12 probe unavailable");
    return present;
}

bool is_dx12(IDXGISwapChain* chain) {
    ID3D12Device* device = nullptr;
    const bool yes = SUCCEEDED(chain->GetDevice(__uuidof(ID3D12Device), reinterpret_cast<void**>(&device)));
    release_com(device);
    return yes;
}

bool initialise(IDXGISwapChain* chain, ID3D11Device** device, ID3D11DeviceContext** context) {
    ID3D12Device* d12 = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    if (FAILED(chain->GetDevice(__uuidof(ID3D12Device), reinterpret_cast<void**>(&d12)))) return false;
    IUnknown* identity = nullptr;
    if (SUCCEEDED(chain->QueryInterface(__uuidof(IUnknown), reinterpret_cast<void**>(&identity)))) identity->Release();
    {
        std::lock_guard<std::mutex> lock(g_queue_mutex);
        for (const Binding& binding : g_bindings) {
            if (binding.chain == identity && same_device(binding.queue, d12)) {
                queue = binding.queue;
                break;
            }
        }
        if (!queue) {
            for (ID3D12CommandQueue* candidate : g_queues) {
                if (!same_device(candidate, d12)) continue;
                if (queue) { queue = nullptr; break; }
                queue = candidate;
            }
        }
        if (queue) queue->AddRef();
    }
    if (!queue) {
        release_com(d12);
        return false;
    }
    const HMODULE d3d11 = LoadLibraryW(L"d3d11.dll");
    const auto create = d3d11 ? reinterpret_cast<PFN_D3D11ON12_CREATE_DEVICE>(GetProcAddress(d3d11, "D3D11On12CreateDevice")) : nullptr;
    IUnknown* queues[] = {queue};
    const HRESULT hr = create ? create(d12, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, queues, 1, 0, device, context, nullptr)
                              : E_NOINTERFACE;
    release_com(queue);
    release_com(d12);
    if (FAILED(hr)) {
        SLOG("overlay: D3D11On12CreateDevice failed (%#lx)", hr);
        return false;
    }
    if (FAILED((*device)->QueryInterface(__uuidof(ID3D11On12Device), reinterpret_cast<void**>(&g_interop)))) {
        release_com(*context);
        release_com(*device);
        return false;
    }
    SLOG("overlay: DX12 via D3D11On12");
    return true;
}

ID3D11Texture2D* acquire(IDXGISwapChain* chain) {
    if (!g_interop) return nullptr;
    IDXGISwapChain3* chain3 = nullptr;
    UINT index = 0;
    if (SUCCEEDED(chain->QueryInterface(__uuidof(IDXGISwapChain3), reinterpret_cast<void**>(&chain3)))) {
        index = chain3->GetCurrentBackBufferIndex();
        chain3->Release();
    }
    ID3D12Resource* resource = nullptr;
    if (FAILED(chain->GetBuffer(index, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&resource)))) return nullptr;
    ID3D11Texture2D* back = nullptr;
    D3D11_RESOURCE_FLAGS flags = {};
    flags.BindFlags = D3D11_BIND_RENDER_TARGET;
    const HRESULT hr = g_interop->CreateWrappedResource(resource, &flags, D3D12_RESOURCE_STATE_PRESENT,
                                                         D3D12_RESOURCE_STATE_PRESENT, __uuidof(ID3D11Texture2D),
                                                         reinterpret_cast<void**>(&back));
    resource->Release();
    if (FAILED(hr)) return nullptr;
    ID3D11Resource* resources[] = {back};
    g_interop->AcquireWrappedResources(resources, 1);
    return back;
}

void release(ID3D11Texture2D* back, ID3D11DeviceContext* context) {
    if (!back || !g_interop) return;
    ID3D11Resource* resources[] = {back};
    g_interop->ReleaseWrappedResources(resources, 1);
    context->Flush();
}

}  // namespace sampde::dx12bridge
