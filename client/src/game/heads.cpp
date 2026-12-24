#include "game/heads.h"

#include <windows.h>

#include "game/actrules.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/world.h"
#include "hooks.h"
#include "log.h"
#include "settings.h"

namespace sampde::heads {
namespace {

using ped::Vec3;

constexpr uint32_t kEveryMs = 200;
constexpr float kAhead = 20;
constexpr float kSpeed = 0.1f;  // as samp.dll calls it
constexpr int kBlendMs = 500, kPriority = 3;

bool g_ready = false;

using LookAtFn = void(__fastcall*)(uintptr_t manager, const char* purpose, uintptr_t ped, uintptr_t at, int32_t ms, int32_t bone,
                                   const Vec3* where, bool torso, float speed, int32_t blend_ms, int32_t priority, bool forced);

bool turn(uintptr_t ped, const Vec3& where, int ms) {
    __try {
        mem::fn<LookAtFn>(off::kFnLookAt)(0, "", ped, 0, ms, -1, &where, false, kSpeed, kBlendMs, kPriority, false);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

bool install() {
    g_ready = hooks::check("IKChainManager_c::LookAt", &mem::at<uint8_t>(off::kFnLookAt), off::kSigLookAt);
    return g_ready;
}

void look(uintptr_t ped, const Vec3& front, int ms, int special_action, uint32_t& told_at) {
    const uint32_t now = world::time_ms();
    if (!g_ready || !ped || now - told_at < kEveryMs || !settings::get(settings::Key::HeadMove)) return;
    told_at = now;
    const float length = front.x * front.x + front.y * front.y + front.z * front.z;
    if (acting::holds_to_mouth(special_action) || !(length > 0.5f && length < 1.5f)) return;
    const Vec3 at = ped::position(ped);
    if (turn(ped, {at.x + front.x * kAhead, at.y + front.y * kAhead, at.z + front.z * kAhead}, ms)) return;
    g_ready = false;
    SLOG("heads: the game failed on one, they stay as they are from now on");
}

}  // namespace sampde::heads
