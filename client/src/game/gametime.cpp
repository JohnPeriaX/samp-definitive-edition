#include "game/gametime.h"

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::gametime {
namespace {

using mem::at;

using UpdateFn = void (*)();
UpdateFn o_update = nullptr;

double g_left = 0;  // of the frames so far, milliseconds

void hk_update() {
    const uint32_t frame = at<uint32_t>(off::kFrameCounter), before = at<uint32_t>(off::kTimeMsWhole);
    o_update();
    if (at<uint32_t>(off::kFrameCounter) == frame) return;  // the clock has not started yet
    g_left += at<float>(off::kTimeStepWhole) * 20.0 - (at<uint32_t>(off::kTimeMsWhole) - before);
    if (g_left < 1) return;
    g_left = g_left < 2 ? g_left - 1 : 0;
    ++at<uint32_t>(off::kTimeMsWhole);
    ++at<uint32_t>(off::kTimeMs);
}

}  // namespace

bool install() {
    return hooks::attach("CTimer::Update", &at<uint8_t>(off::kFnTimerUpdate), off::kSigTimerUpdate,
                         reinterpret_cast<void*>(&hk_update), reinterpret_cast<void**>(&o_update));
}

}  // namespace sampde::gametime
