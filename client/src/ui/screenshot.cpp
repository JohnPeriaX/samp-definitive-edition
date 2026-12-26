#include "ui/screenshot.h"

#include <windows.h>
#include <d3d11.h>
#include <wincodec.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "lang.h"
#include "log.h"
#include "ui/chat.h"
#include "userfiles.h"

namespace sampde::screenshot {
namespace {

using lang::Id;
using lang::tr;

std::atomic<bool> g_wanted{false};
std::atomic<bool> g_saving{false};

// A finer scene is three frames behind in the engine's threads, and its edges come together from eight of them.
constexpr int kFrames = 11;
constexpr ULONGLONG kLongestMs = 700;
std::atomic<Finer> g_finer{nullptr};
bool g_is_finer = false;  // render thread, with the next two
int g_frames = 0;
ULONGLONG g_since = 0;

struct Picture {
    UINT width = 0, height = 0;
    std::vector<uint8_t> bgr;
};

// The first free name. The file is made here, so that a second picture does not take the same one.
std::wstring free_name(const std::wstring& dir) {
    for (int n = 0; n < 10000; ++n) {
        wchar_t name[32];
        swprintf_s(name, L"\\sa-mp-%03d.png", n);
        const HANDLE f = CreateFileW((dir + name).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS) continue;
            return {};
        }
        CloseHandle(f);
        return dir + name;
    }
    return {};
}

template <typename T>
struct Com {
    T* p = nullptr;
    Com() = default;
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    ~Com() {
        if (p) p->Release();
    }
    T* operator->() const { return p; }
};

bool encode(const std::wstring& path, Picture& picture) {
    Com<IWICImagingFactory> factory;
    Com<IWICStream> stream;
    Com<IWICBitmapEncoder> encoder;
    Com<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    const UINT pitch = picture.width * 3;
    return SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory.p))) &&
           SUCCEEDED(factory->CreateStream(&stream.p)) &&
           SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
           SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder.p)) &&
           SUCCEEDED(encoder->Initialize(stream.p, WICBitmapEncoderNoCache)) &&
           SUCCEEDED(encoder->CreateNewFrame(&frame.p, nullptr)) && SUCCEEDED(frame->Initialize(nullptr)) &&
           SUCCEEDED(frame->SetSize(picture.width, picture.height)) && SUCCEEDED(frame->SetPixelFormat(&format)) &&
           format == GUID_WICPixelFormat24bppBGR &&
           SUCCEEDED(frame->WritePixels(picture.height, pitch, static_cast<UINT>(picture.bgr.size()), picture.bgr.data())) &&
           SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
}

void save(Picture picture) {
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    const std::wstring dir = user_dir(L"screens"), path = dir.empty() ? dir : free_name(dir);
    const bool ok = !path.empty() && encode(path, picture);
    if (!ok && !path.empty()) DeleteFileW(path.c_str());
    if (com) CoUninitialize();
    SLOG("screenshot: %s", ok ? log::utf8(path.c_str()).c_str() : "not saved");
    if (ok) chat::say(tr(Id::say_screenshot, {{"file", log::utf8(path.substr(path.find_last_of(L'\\') + 1).c_str())}}));
    else chat::say(tr(Id::say_screenshot_failed));
    g_saving = false;
}

}  // namespace

void request() {
    if (!g_saving) g_wanted = true;
}

void set_finer(Finer finer) { g_finer = finer; }

bool due(int width, int height) {
    if (!g_wanted) return false;
    if (!g_is_finer) {
        const Finer finer = g_finer;
        g_is_finer = finer && finer(true, width, height);
        g_frames = 0;
        g_since = GetTickCount64();
        return !g_is_finer;
    }
    if (++g_frames < kFrames && GetTickCount64() - g_since < kLongestMs) return false;
    g_is_finer = false;
    g_finer.load()(false, width, height);  // this picture is finished already
    return true;
}

void take(ID3D11Device* device, ID3D11DeviceContext* context, ID3D11Texture2D* picture) {
    g_wanted = false;
    D3D11_TEXTURE2D_DESC desc = {};
    picture->GetDesc(&desc);
    enum { kUnknown, kRgba, kBgra, kTenBit } order = kUnknown;
    switch (desc.Format) {
    case DXGI_FORMAT_R8G8B8A8_TYPELESS:
    case DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: order = kRgba; break;
    case DXGI_FORMAT_B8G8R8A8_TYPELESS:
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
    case DXGI_FORMAT_B8G8R8X8_UNORM: order = kBgra; break;
    case DXGI_FORMAT_R10G10B10A2_TYPELESS:
    case DXGI_FORMAT_R10G10B10A2_UNORM: order = kTenBit; break;
    default: break;
    }
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = desc.MiscFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Com<ID3D11Texture2D> copy;
    D3D11_MAPPED_SUBRESOURCE map = {};
    if (order == kUnknown || desc.SampleDesc.Count != 1 || FAILED(device->CreateTexture2D(&desc, nullptr, &copy.p))) {
        SLOG("screenshot: picture format %d, %u samples: cannot be read", desc.Format, desc.SampleDesc.Count);
        chat::say(tr(Id::say_screenshot_failed));
        return;
    }
    context->CopyResource(copy.p, picture);
    if (FAILED(context->Map(copy.p, 0, D3D11_MAP_READ, 0, &map))) return;
    Picture out;
    out.width = desc.Width;
    out.height = desc.Height;
    out.bgr.resize(static_cast<size_t>(desc.Width) * desc.Height * 3);
    uint8_t* to = out.bgr.data();
    for (UINT y = 0; y < desc.Height; ++y) {
        const uint8_t* from = static_cast<const uint8_t*>(map.pData) + static_cast<size_t>(y) * map.RowPitch;
        for (UINT x = 0; x < desc.Width; ++x, from += 4, to += 3) {
            if (order == kTenBit) {
                uint32_t v;
                memcpy(&v, from, 4);
                to[0] = static_cast<uint8_t>(v >> 22);
                to[1] = static_cast<uint8_t>(v >> 12);
                to[2] = static_cast<uint8_t>(v >> 2);
            } else {
                to[0] = from[order == kRgba ? 2 : 0];
                to[1] = from[1];
                to[2] = from[order == kRgba ? 0 : 2];
            }
        }
    }
    context->Unmap(copy.p, 0);
    g_saving = true;
    std::thread(save, std::move(out)).detach();  // packing it takes a while
}

}  // namespace sampde::screenshot
