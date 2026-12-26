#include "game/outdoors.h"

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::outdoors {
namespace {

bool g_heard = true;
using UpdateFn = void(__fastcall*)(uintptr_t self, uintptr_t sound, int16_t played);
UpdateFn o_update = nullptr;

void __fastcall hk_update(uintptr_t self, uintptr_t sound, int16_t played) {
    if (g_heard) return o_update(self, sound, played);
    int32_t& area = mem::at<int32_t>(off::kCurrentArea);
    const int32_t was = area;
    area = 1;
    o_update(self, sound, played);
    area = was;
}

}  // namespace

bool install() {
    return hooks::attach("CAEWeatherAudioEntity::UpdateParameters", &mem::at<uint8_t>(off::kFnWeatherSound), off::kSigWeatherSound,
                         reinterpret_cast<void*>(&hk_update), reinterpret_cast<void**>(&o_update));
}

void hear(bool on) { g_heard = on; }

}  // namespace sampde::outdoors
