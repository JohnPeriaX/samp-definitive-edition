#include "audio.h"

#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>

#include <thread>

#include "log.h"
#include "ui/loading.h"
#include "ui/overlay.h"

namespace sampde::audio {
namespace {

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

// Mutes or unmutes this process on every output device: the game plays on the default one, which the player may
// change meanwhile. Returns how many sessions took it.
int set_mute(bool on) {
    Com<IMMDeviceEnumerator> devices;
    Com<IMMDeviceCollection> all;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices.p))) ||
        FAILED(devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &all.p)))
        return 0;
    UINT count = 0;
    all->GetCount(&count);
    int done = 0;
    for (UINT i = 0; i < count; ++i) {
        Com<IMMDevice> device;
        Com<IAudioSessionManager> sessions;
        Com<ISimpleAudioVolume> volume;
        if (SUCCEEDED(all->Item(i, &device.p)) &&
            SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&sessions.p))) &&
            SUCCEEDED(sessions->GetSimpleAudioVolume(nullptr, FALSE, &volume.p)) && SUCCEEDED(volume->SetMute(on, nullptr)))
            ++done;
    }
    return done;
}

void run() {
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    // From the start of the process, before the logos of the game make their sounds, until the loading screen is
    // gone. Again and again: the game opens its sound late, and on a device of its choice. Should the overlay never
    // draw, there is no loading screen either.
    bool told = false, covered = false;
    const ULONGLONG start = GetTickCount64();
    while (true) {
        const ULONGLONG now = GetTickCount64();
        const bool covering = loading::covering();
        covered = covered || covering;
        if (covered && !covering) break;                                  // the game is shown
        if (!covered && now - start > 20000) break;                       // no loading screen came
        if (covered && !overlay::active() && now - start > 30000) break;  // nothing draws
        const int sessions = set_mute(true);
        if (!told && sessions) SLOG("audio: the game is silent while it loads (%d devices)", sessions);
        told = told || sessions;
        Sleep(covered ? 250 : 40);
    }
    // A mute left behind would stay with the game: Windows keeps it.
    for (int i = 0; i < 3; ++i) {
        set_mute(false);
        Sleep(400);
    }
    SLOG("audio: the game is heard");
    if (com) CoUninitialize();
}

}  // namespace

void install() { std::thread(run).detach(); }

}  // namespace sampde::audio
