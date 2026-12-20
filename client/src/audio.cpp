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
// change meanwhile. The default session (made now when the game has none yet) and every other session of this
// process: a stream opened with a session of its own is not in the default one. Returns how many sessions took it.
int set_mute(bool on) {
    Com<IMMDeviceEnumerator> devices;
    Com<IMMDeviceCollection> all;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices.p))) ||
        FAILED(devices->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &all.p)))
        return 0;
    const DWORD me = GetCurrentProcessId();
    UINT count = 0;
    all->GetCount(&count);
    int done = 0;
    for (UINT i = 0; i < count; ++i) {
        Com<IMMDevice> device;
        Com<IAudioSessionManager2> sessions;
        if (FAILED(all->Item(i, &device.p)) ||
            FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&sessions.p))))
            continue;
        {
            Com<ISimpleAudioVolume> volume;
            if (SUCCEEDED(sessions->GetSimpleAudioVolume(nullptr, FALSE, &volume.p)) && SUCCEEDED(volume->SetMute(on, nullptr)))
                ++done;
        }
        Com<IAudioSessionEnumerator> list;
        int n = 0;
        if (FAILED(sessions->GetSessionEnumerator(&list.p)) || FAILED(list->GetCount(&n))) continue;
        for (int k = 0; k < n; ++k) {
            Com<IAudioSessionControl> control;
            Com<IAudioSessionControl2> control2;
            Com<ISimpleAudioVolume> volume;
            DWORD pid = 0;
            if (FAILED(list->GetSession(k, &control.p)) ||
                FAILED(control->QueryInterface(__uuidof(IAudioSessionControl2), reinterpret_cast<void**>(&control2.p))) ||
                FAILED(control2->GetProcessId(&pid)) || pid != me)
                continue;
            if (SUCCEEDED(control->QueryInterface(__uuidof(ISimpleAudioVolume), reinterpret_cast<void**>(&volume.p))) &&
                SUCCEEDED(volume->SetMute(on, nullptr)))
                ++done;
        }
    }
    return done;
}

void run() {
    const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    // From the start of the process, before the logos of the game make their sounds, until the loading screen is
    // gone. Again and again: the game opens its sound late, and on a device of its choice. Should the overlay never
    // draw, there is no loading screen either.
    bool told = false, covered = false;
    int last = 0;
    ULONGLONG shown = 0;
    const ULONGLONG start = GetTickCount64();
    while (true) {
        const ULONGLONG now = GetTickCount64();
        const bool covering = loading::covering();
        covered = covered || covering;
        // The game is shown: 2 s more, for what the game plays as its loading ends.
        if (covered && !covering && !shown) shown = now;
        if (shown && now - shown > 2000) break;
        if (!covered && now - start > 20000) break;                       // no loading screen came
        if (covered && !overlay::active() && now - start > 30000) break;  // nothing draws
        const int sessions = set_mute(true);
        if (!told && sessions) SLOG("audio: the game is silent while it loads (%d sessions)", sessions);
        if (told && sessions != last) SLOG("audio: %d sessions silent now, %.1f s in", sessions, (now - start) / 1000.0);
        told = told || sessions;
        last = sessions;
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
