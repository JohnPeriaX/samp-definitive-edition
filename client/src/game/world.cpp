#include "game/world.h"

#include "game/memory.h"
#include "game/offsets.h"

namespace sampde::world {

using ped::Vec3;

bool to_screen(const Vec3& p, ScreenPoint& out) {
    // bool CSprite::CalcScreenCoors(const CVector&, CVector*, float* w, float* h, bool check_far, bool check_near)
    using Fn = bool(__fastcall*)(const Vec3*, Vec3*, float*, float*, bool, bool);
    Vec3 screen;
    if (!mem::fn<Fn>(off::kFnCalcScreenCoords)(&p, &screen, nullptr, nullptr, false, true)) return false;
    out = {screen.x, screen.y, screen.z};
    return true;
}

Vec3 camera() {
    const uintptr_t matrix = mem::at<uintptr_t>(off::kCamera + off::kEntityMatrix);
    return matrix ? mem::field<Vec3>(matrix, 0x30) : mem::at<Vec3>(off::kCamera + off::kEntityPosition);
}

bool in_sight(const Vec3& from, const Vec3& to) {
    // bool CWorld::GetIsLineOfSightClear(a, b, buildings, vehicles, peds, objects, dummies, see_through, camera)
    using Fn = bool(__fastcall*)(const Vec3*, const Vec3*, bool, bool, bool, bool, bool, bool, bool);
    return mem::fn<Fn>(off::kFnLineOfSightClear)(&from, &to, true, false, false, true, false, false, false);
}

uint32_t frame() { return mem::at<uint32_t>(off::kFrameCounter); }

uint32_t time_ms() { return mem::at<uint32_t>(off::kTimeMs); }

}  // namespace sampde::world
