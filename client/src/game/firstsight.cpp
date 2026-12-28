#include "game/firstsight.h"

#include <windows.h>

#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/pickups.h"
#include "game/realload.h"
#include "hooks.h"
#include "log.h"

namespace sampde::firstsight {
namespace {

using CreateFn = uintptr_t(__fastcall*)(uintptr_t object);
CreateFn o_create = nullptr;
bool g_broken = false;

bool guarded(uintptr_t object, uintptr_t actor) {
    __try {
        if (mem::field<uint32_t>(object, off::kObjectFlags) & off::kObjectIsPickup) pickups::pictured(object, actor);
        else objects::pictured(object, actor);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

uintptr_t __fastcall hk_create(uintptr_t object) {
    const uintptr_t before = mem::field<uintptr_t>(object, off::kEntityRwObject);
    const uintptr_t made = o_create(object);
    const uintptr_t actor = mem::field<uintptr_t>(object, off::kEntityRwObject);
    if (!actor) realload::missed(object);
    if (!g_broken && actor && actor != before && !guarded(object, actor)) {
        g_broken = true;
        SLOG("firstsight: looking after a new actor failed: they are seen to a frame later from now on");
    }
    return made;
}

}  // namespace

bool install() {
    return hooks::attach("CObject::CreateRwObject", &mem::at<uint8_t>(off::kFnObjectActor), off::kSigObjectActor,
                         reinterpret_cast<void*>(&hk_create), reinterpret_cast<void**>(&o_create));
}

}  // namespace sampde::firstsight
