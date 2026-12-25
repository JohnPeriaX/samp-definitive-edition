#include "game/world.h"

#include <cmath>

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

bool direction(float x, float y, Vec3& way) {
    // How far a step to the side and one up go on the screen says how far to go for that pixel.
    const Vec3 eye = camera(), front = mem::at<Vec3>(off::kCamFront);
    const float flat = std::hypot(front.x, front.y);
    if (flat < 0.001f) return false;
    const Vec3 side = {front.y / flat, -front.x / flat, 0};
    const Vec3 up = {side.y * front.z - side.z * front.y, side.z * front.x - side.x * front.z, side.x * front.y - side.y * front.x};
    constexpr float kFar = 10;
    const auto at = [&](float right, float high) -> Vec3 {
        return {eye.x + front.x * kFar + side.x * right + up.x * high, eye.y + front.y * kFar + side.y * right + up.y * high,
                eye.z + front.z * kFar + side.z * right + up.z * high};
    };
    ScreenPoint middle, right, high;
    if (!to_screen(at(0, 0), middle) || !to_screen(at(1, 0), right) || !to_screen(at(0, 1), high)) return false;
    const float ax = right.x - middle.x, ay = right.y - middle.y, bx = high.x - middle.x, by = high.y - middle.y;
    const float whole = ax * by - ay * bx, dx = x - middle.x, dy = y - middle.y;
    if (std::fabs(whole) < 0.001f) return false;
    const Vec3 to = at((dx * by - dy * bx) / whole, (ax * dy - ay * dx) / whole);
    const Vec3 d = {to.x - eye.x, to.y - eye.y, to.z - eye.z};
    const float length = std::hypot(d.x, d.y, d.z);
    way = {d.x / length, d.y / length, d.z / length};
    return true;
}

uintptr_t object_on(const Vec3& from, const Vec3& to) {
    // bool CWorld::ProcessLineOfSight(a, b, CColPoint& hit, CEntity*& what, buildings, vehicles, peds, objects, ...),
    // see footing.cpp
    using Fn = bool(__fastcall*)(const Vec3*, const Vec3*, float*, uintptr_t*, bool, bool, bool, bool, bool, bool, bool, bool,
                                 uintptr_t);
    alignas(16) float hit[32] = {};
    uintptr_t what = 0;
    return mem::fn<Fn>(off::kFnProcessLineOfSight)(&from, &to, hit, &what, false, false, false, true, false, false, false, false, 0) ? what : 0;
}

bool in_sight(const Vec3& from, const Vec3& to) {
    // bool CWorld::GetIsLineOfSightClear(a, b, buildings, vehicles, peds, objects, dummies, see_through, camera)
    using Fn = bool(__fastcall*)(const Vec3*, const Vec3*, bool, bool, bool, bool, bool, bool, bool);
    return mem::fn<Fn>(off::kFnLineOfSightClear)(&from, &to, true, false, false, true, false, false, false);
}

uint32_t frame() { return mem::at<uint32_t>(off::kFrameCounter); }

uint32_t time_ms() { return mem::at<uint32_t>(off::kTimeMs); }

}  // namespace sampde::world
