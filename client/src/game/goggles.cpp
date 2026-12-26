#include "game/goggles.h"

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "hooks.h"

namespace sampde::goggles {
namespace {

using PutOnFn = void(__fastcall*)(uintptr_t ped, int32_t model, bool* effect);
PutOnFn o_put_on = nullptr;

bool g_nobody_sees = false;  // the effect of the others' goggles

// The ped keeps the place of its effect and clears it when the goggles come off.
void __fastcall hk_put_on(uintptr_t ped, int32_t model, bool* effect) {
    o_put_on(ped, model, ped == ped::local() ? effect : &g_nobody_sees);
}

}  // namespace

bool install() {
    return hooks::attach("CPed::AddGogglesModel", &mem::at<uint8_t>(off::kFnPutOnGoggles), off::kSigPutOnGoggles,
                         reinterpret_cast<void*>(&hk_put_on), reinterpret_cast<void**>(&o_put_on));
}

}  // namespace sampde::goggles
