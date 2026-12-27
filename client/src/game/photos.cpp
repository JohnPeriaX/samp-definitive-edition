#include "game/photos.h"

#include <windows.h>

#include <cstdint>
#include <utility>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/remote.h"
#include "hooks.h"
#include "ui/screenshot.h"

namespace sampde::photos {
namespace {

constexpr ULONGLONG kLongestMs = 1500;  // without its display: nothing is drawn, or the picture cannot be read

// Neither the weapon nor who holds it is handed on, the function has no use for them.
using TakeFn = bool(__fastcall*)(uint64_t, uint64_t, const ped::Vec3* flash);
TakeFn o_take = nullptr;
ULONGLONG g_since = 0;  // our camera has taken one, and it is not saved yet

bool __fastcall hk_take(uint64_t a, uint64_t b, const ped::Vec3* flash) {
    if (remote::somebody_acts()) {
        // Of another player's camera the flash is to be seen here. The picture would be one of our view.
        int16_t& mode = mem::at<int16_t>(off::kCamMode + mem::at<uint8_t>(off::kCameraActiveCam) * off::kCamSize);
        const int16_t was = std::exchange(mode, off::kCamModeFollowPed);
        o_take(a, b, flash);
        mode = was;
        return true;
    }
    const bool taken = o_take(a, b, flash);
    if (taken && screenshot::photograph()) g_since = GetTickCount64();
    return taken;
}

}  // namespace

bool install() {
    return hooks::attach("CWeapon::TakePhotograph", &mem::at<uint8_t>(off::kFnTakePhotograph), off::kSigTakePhotograph,
                         reinterpret_cast<void*>(&hk_take), reinterpret_cast<void**>(&o_take));
}

// The game leaves its display away for two frames, but the picture is a few more behind.
void update() {
    if (!g_since) return;
    const bool waits = screenshot::photographing() && GetTickCount64() - g_since < kLongestMs;
    mem::at<uint8_t>(off::kPhotoTaken) = waits;
    mem::at<uint8_t>(off::kPhotoOver) = 0;
    mem::at<int32_t>(off::kPhotoFrames) = waits ? 1000 : 0;  // one less at the turn of every player here
    if (!waits) g_since = 0;
}

}  // namespace sampde::photos
