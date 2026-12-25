#include "game/ahead.h"

#include <intrin.h>

#include <cstring>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"
#include "perf.h"
#include "settings.h"

namespace sampde::ahead {
namespace {

using WaitFn = void(__fastcall*)(uintptr_t pool);
WaitFn o_wait = nullptr;

// The pool of render targets waits for the other thread to be done with their last change of state. That matters only before
// it deletes some: what is to be deleted collects in a list, and the pool's own tick, once a frame, waits and empties it.
// The start of a picture needs no wait: its own changes are lined up behind the others.
constexpr int kMostToDelete = 64;  // the tick has not come for long: then as the game does it
constexpr uintptr_t kCallSize = 5;

void __fastcall hk_wait(uintptr_t pool) {
    if (reinterpret_cast<uintptr_t>(_ReturnAddress()) == mem::g_base + off::kTargetsWritableWait + kCallSize &&
        settings::get(settings::Key::FpsBoost) && mem::field<int32_t>(pool, off::kTargetsToDelete) < kMostToDelete) {
        perf::went_ahead();
        return;
    }
    o_wait(pool);
}

}  // namespace

bool install() {
    // The one call that may go without a wait: it must be where we take it for.
    const uintptr_t call = mem::g_base + off::kTargetsWritableWait;
    if (!hooks::check("the start of a picture", reinterpret_cast<const void*>(call), off::kSigTargetsWritableWait)) return false;
    int32_t way = 0;
    std::memcpy(&way, reinterpret_cast<const void*>(call + 1), sizeof(way));
    if (call + kCallSize + way != mem::g_base + off::kFnTargetsWait) return false;
    return hooks::attach("the wait before a picture", reinterpret_cast<void*>(mem::g_base + off::kFnTargetsWait), off::kSigTargetsWait,
                         reinterpret_cast<void*>(&hk_wait), reinterpret_cast<void**>(&o_wait));
}

}  // namespace sampde::ahead
