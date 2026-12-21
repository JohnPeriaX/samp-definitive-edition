#include "audio.h"

#include <windows.h>
#include <audiopolicy.h>
#include <mmdeviceapi.h>

#include <atomic>
#include <endpointvolume.h>
#include <thread>

#include "log.h"
#include "ui/loading.h"
#include "ui/overlay.h"

namespace sampde::audio {
namespace {

std::atomic<bool> g_in_world{false};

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
// `on` -1 changes nothing. `loudest`: the highest peak of the sessions of this process, 0..1, for the log.
int set_mute(int on, float* loudest = nullptr) {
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
            if (on >= 0 && SUCCEEDED(sessions->GetSimpleAudioVolume(nullptr, FALSE, &volume.p)) &&
                SUCCEEDED(volume->SetMute(on, nullptr)))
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
            if (on >= 0 && SUCCEEDED(control->QueryInterface(__uuidof(ISimpleAudioVolume), reinterpret_cast<void**>(&volume.p))) &&
                SUCCEEDED(volume->SetMute(on, nullptr)))
                ++done;
            Com<IAudioMeterInformation> meter;
            float peak = 0;
            if (loudest &&
                SUCCEEDED(control->QueryInterface(__uuidof(IAudioMeterInformation), reinterpret_cast<void**>(&meter.p))) &&
                SUCCEEDED(meter->GetPeakValue(&peak)) && peak > *loudest)
                *loudest = peak;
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
    int last = 0, sounds = 0;
    bool sounding = false;
    ULONGLONG shown = 0, in_world = 0;
    const ULONGLONG start = GetTickCount64();
    // When the game plays something, from the peaks of its sessions: what the player hears, or would hear.
    auto listen = [&](float loudest, ULONGLONG now, bool muted) {
        if (!sounding && loudest > 0.05f && sounds < 40) {
            ++sounds;
            SLOG("audio: a sound at %.1f s, peak %.2f%s", (now - start) / 1000.0, loudest, muted ? " (silenced)" : "");
        }
        sounding = loudest > 0.02f;
    };
    while (true) {
        const ULONGLONG now = GetTickCount64();
        const bool covering = loading::covering();
        covered = covered || covering;
        if (covered && !covering && !shown) shown = now;
        if (g_in_world && !in_world) in_world = now;
        // Until the player is in the world, 1.5 s more: the spray can of the game's loading was still heard after
        // the picture of ours went. 90 s at most after it (a long login).
        if (in_world && now - in_world > 1500) break;
        if (shown && now - shown > 90000) break;
        if (!covered && now - start > 20000) break;                       // no loading screen came
        if (covered && !overlay::active() && now - start > 30000) break;  // nothing draws
        float loudest = 0;
        const int sessions = set_mute(1, &loudest);
        listen(loudest, now, true);
        if (!told && sessions) SLOG("audio: the game is silent while it loads (%d sessions)", sessions);
        if (told && sessions != last) SLOG("audio: %d sessions silent now, %.1f s in", sessions, (now - start) / 1000.0);
        told = told || sessions;
        last = sessions;
        Sleep(covered ? 100 : 40);
    }
    // A mute left behind would stay with the game: Windows keeps it.
    for (int i = 0; i < 3; ++i) {
        set_mute(0);
        Sleep(400);
    }
    SLOG("audio: the game is heard, %.1f s in", (GetTickCount64() - start) / 1000.0);
    // What plays in the next half minute, for the log.
    const ULONGLONG heard = GetTickCount64();
    while (GetTickCount64() - heard < 30000 && sounds < 40) {
        float loudest = 0;
        set_mute(-1, &loudest);
        listen(loudest, GetTickCount64(), false);
        Sleep(100);
    }
    if (com) CoUninitialize();
}

}  // namespace

void install() { std::thread(run).detach(); }

void in_the_world() { g_in_world = true; }

}  // namespace sampde::audio
