#include "game/climbing.h"

#include <cmath>
#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::climbing {
namespace {

using mem::field;
using ped::Vec3;

constexpr float kMost = 0.2f;  // of the game, for a way of more than 0.32 m

using ProcessFn = bool(__fastcall*)(uintptr_t task, uintptr_t ped);
using PointSpeedFn = Vec3*(__fastcall*)(uintptr_t entity, Vec3* speed, const Vec3* offset);
ProcessFn o_process = nullptr;

// As the game itself asks for it.
Vec3 speed_of(uintptr_t entity, const Vec3& where) {
    if (!entity || (field<uint32_t>(entity, off::kEntityFlags) & (off::kEntityAsleep | off::kEntityWaitsForGround))) return {};
    const int kind = field<uint8_t>(entity, off::kEntityStatus) & 7;
    if (kind != off::kEntityIsVehicle && kind != off::kEntityIsPed && kind != off::kEntityIsObject) return {};
    const Vec3 middle = ped::position(entity), offset = {where.x - middle.x, where.y - middle.y, where.z - middle.z};
    Vec3 speed{};
    mem::fn<PointSpeedFn>(off::kFnSpeedOfPoint)(entity, &speed, &offset);
    return speed;
}

bool __fastcall hk_process(uintptr_t task, uintptr_t ped) {
    const bool over = o_process(task, ped);
    if (over) return true;
    Vec3& speed = field<Vec3>(ped, off::kPhysicalSpeed);
    speed = bounded(speed, speed_of(field<uintptr_t>(task, off::kClimbedEntity), ped::position(ped)));
    return false;
}

}  // namespace

Vec3 bounded(const Vec3& speed, const Vec3& ledge) {
    const Vec3 way = {speed.x - ledge.x, speed.y - ledge.y, speed.z - ledge.z};
    const float fast = std::sqrt(way.x * way.x + way.y * way.y + way.z * way.z);
    if (!(fast > kMost)) return speed;
    const float share = kMost / fast;
    return {ledge.x + way.x * share, ledge.y + way.y * share, ledge.z + way.z * share};
}

bool install() {
    if (!hooks::check("the speed of a point", &mem::at<uint8_t>(off::kFnSpeedOfPoint), off::kSigSpeedOfPoint)) return false;
    return hooks::attach("CTaskSimpleClimb::ProcessPed", &mem::at<uint8_t>(off::kFnClimb), off::kSigClimb,
                         reinterpret_cast<void*>(&hk_process), reinterpret_cast<void**>(&o_process));
}

}  // namespace sampde::climbing
