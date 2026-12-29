#include "game/sacamera.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
#include <vector>

#include "game/followcam.h"
#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/vehicles.h"
#include "hooks.h"
#include "log.h"

namespace sampde::sacamera {
namespace {

using followcam::Vec;
using mem::at;
using mem::field;

constexpr float kFov = 70, kWidest = 100;    // degrees; a fast car widens the view
constexpr float kFovSpeed = 0.4f;            // metres in 1/50 s
constexpr float kFovBack = 0.98f;
constexpr float kFullTurn = 6.2831853f;
constexpr float kTurn = -0.002f;             // radians for a step of the mouse, on foot and at 70 degrees
constexpr float kTiltOfGame = 4.0f / 3;      // up and down the game takes only three quarters of that
constexpr float kInVehicle = 0.8f;           // and in a vehicle the old game turns so much slower
constexpr float kCloseCarZoom = -0.65f, kClosePedZoom = 0.5f;  // in the zones of the map that want the camera near
constexpr float kToyHeliPitch = 0.178997f;   // the RC Goblin is seen from higher up
constexpr int kToyHeli = 501;

enum Device { kTouch, kGamepad, kMouse };

using FollowFn = void(__fastcall*)(uintptr_t cam, const Vec* target, float orientation, float speed_var,
                                   float speed_wanted, bool keep_angles);
using FovFn = void(__fastcall*)(float fov, bool cutscene);

// The camera is a ball that looks for its way from the player back to its place (SA's CColSphere).
struct Ball {
    Vec middle;
    float radius;
};
using GathersFn = bool(__fastcall*)(const Ball* from, const Ball* to);
using GathersOneFn = bool(__fastcall*)(const Ball* from, const Ball* to, uintptr_t entity);

FollowFn o_ped = nullptr, o_car = nullptr;
using AimFn = void(__fastcall*)(uintptr_t cam, const Vec* target, float orientation, float speed_var, float speed_wanted);
AimFn o_aim = nullptr;
FovFn o_fov = nullptr;
GathersFn o_gathers = nullptr;
bool g_online = false, g_car_off = false;
followcam::State g_state;

// A zoom on its way to the step the player chose: it moves once a frame, however many cams follow somebody.
struct Zoom {
    float value = 0;
    uint32_t moved_at = 0;
    bool known = false;

    float to(float wanted) {
        const uint32_t now = at<uint32_t>(off::kTimeMs);
        if (!known) value = wanted;
        else if (now != moved_at) value = followcam::glide(value, wanted, at<float>(off::kTimeStep));
        known = true;
        moved_at = now;
        return value;
    }
};
Zoom g_car_zoom, g_ped_zoom;

Device device() {
    const uintptr_t d = field<uintptr_t>(mem::g_base + off::kInputDevices, sizeof(uintptr_t) * at<int32_t>(off::kInputDevice));
    if (!d) return kTouch;
    return static_cast<Device>(field<int(__fastcall**)(uintptr_t)>(d, 0)[off::kVtDeviceKind / 8](d));
}

bool controls_on() { return at<uint16_t>(off::kPads + off::kPadDisabled) == 0; }

bool wheel_open() {
    for (const uintptr_t rva : off::kWheels) {
        const uintptr_t wheel = at<uintptr_t>(rva);
        if (wheel && field<float>(wheel, off::kWheelShown) >= off::kWheelOpen) return true;
    }
    return false;
}

followcam::Row row_of(int model, int type, int kind) {
    switch (model) {
    case 441: case 464: case 564: case 594: return followcam::kRcCar;
    case 465: case 501: return followcam::kRcHeli;
    case 539: return followcam::kCar;  // the Vortex is a plane to the game
    }
    if (type == off::kTypeBike || kind == off::kKindQuad) return followcam::kBike;
    if (kind == off::kKindHeli) return followcam::kHeli;
    if (kind == off::kKindPlane) return followcam::kPlane;
    return kind == off::kKindBoat ? followcam::kBoat : followcam::kCar;
}

followcam::Look look_of(uintptr_t vehicle) {
    switch (mem::fn<int(__fastcall*)(uintptr_t)>(off::kFnVehicleLook)(vehicle)) {
    case 2: return followcam::kLookBike;
    case 3: return followcam::kLookHeli;
    case 4: return followcam::kLookBoat;
    case 5: return followcam::kLookPlane;
    default: return followcam::kLookCar;
    }
}

// Those whose own parts the mouse or the keys move: their view is levelled when the camera comes to them.
bool own_controls(int model, bool automobile, uint32_t flags) {
    constexpr int kModels[] = {406, 443, 486, 520, 524, 525, 530, 531, 564, 592};
    return std::find(std::begin(kModels), std::end(kModels), model) != std::end(kModels) ||
           (automobile && (flags & off::kVehicleHydraulics));
}

struct Box {
    Vec min, max;
};
const Box& box_of(uintptr_t entity) { return *mem::fn<const Box*(__fastcall*)(uintptr_t)>(off::kFnEntityBox)(entity); }

float dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

followcam::Car car_of(uintptr_t v, uintptr_t matrix) {
    followcam::Car c;
    const int model = field<int16_t>(v, off::kEntityModel);
    const int type = field<int32_t>(v, off::kVehicleType), kind = field<int32_t>(v, off::kVehicleKind);
    c.row = row_of(model, type, kind);
    c.look = look_of(v);
    c.right = field<Vec>(matrix, 0);
    c.forward = field<Vec>(matrix, 0x10);
    c.up = field<Vec>(matrix, 0x20);
    c.position = field<Vec>(matrix, 0x30);
    c.speed = field<Vec>(v, off::kPhysicalSpeed);
    c.spin = field<Vec>(v, off::kPhysicalTurnSpeed);
    c.box_min = box_of(v).min;
    c.box_max = box_of(v).max;
    c.above_road = field<float(__fastcall**)(uintptr_t)>(v, 0)[off::kVtAboveRoad / 8](v);
    c.two_wheels = type == off::kTypeBike;
    c.four_wheels = type == off::kTypeAutomobile;
    c.counts_wheels = c.two_wheels || c.four_wheels;
    if (c.counts_wheels) c.wheels = field<uint8_t>(v, c.two_wheels ? off::kBikeWheelsDown : off::kCarWheelsDown);
    c.flies = kind == off::kKindHeli || (kind == off::kKindPlane && field<uint8_t>(v, off::kCarWheelsDown) == 0);
    c.own_controls = own_controls(model, c.four_wheels, field<uint32_t>(v, off::kVehicleFlags));
    c.carries = field<uintptr_t>(v, off::kVehiclePassengers) != 0;
    const uintptr_t trailer = field<uintptr_t>(v, off::kVehicleTrailer);
    if (const uintptr_t m = trailer ? field<uintptr_t>(trailer, off::kEntityMatrix) : 0) {
        c.pulls = true;
        c.pulled_position = field<Vec>(m, 0x30);
        c.pulled_min = box_of(trailer).min;
        c.pulled_max = box_of(trailer).max;
    }
    return c;
}

// The old game widens the view of a fast car first and turns it by the mouse after that.
float widened(float fov, bool restart, const followcam::Car& c, int kind, float dt) {
    if (restart) return kFov;
    if (const float ahead = dot(c.speed, c.forward);
        (kind == off::kTypeAutomobile || kind == off::kTypeBike) && ahead > kFovSpeed)
        fov += (ahead - kFovSpeed) * dt;
    if (fov > kFov) fov = kFov + (fov - kFov) * std::pow(kFovBack, dt);
    return std::clamp(fov, kFov, kWidest);
}

// Hydraulics jump with the mouse.
bool mouse_elsewhere(uintptr_t v, bool automobile) {
    return wheel_open() || (automobile && (field<uint32_t>(v, off::kVehicleFlags) & off::kVehicleHydraulics) &&
                            field<uint8_t>(v, off::kVehicleHopping) != 0);
}

// What the game does last: the camera keeps out of walls, and the frame is told where it looks.
void finish(uintptr_t cam, uintptr_t v, const followcam::Car& c, const Vec& target) {
    constexpr int kCollision[followcam::kRows] = {9, 12, 15, 18, 9, 21, 24};
    const uintptr_t camera = mem::g_base + off::kCamera;
    Vec* const source = &field<Vec>(cam, off::kCamSource);
    if (at<int32_t>(off::kLookDirection) == off::kLookAhead) {
        mem::fn<void(__fastcall*)(int)>(off::kFnCamCollisionKind)(at<int32_t>(off::kCarZoomStep) + kCollision[c.row]);
        at<uintptr_t>(off::kCamCollisionSkips) = v;
        at<int32_t>(off::kCamCollisionSkipped) = 0;
        mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(off::kFnCamCollisionCar)(camera, v);
        Vec seen = target;
        const int model = field<int16_t>(v, off::kEntityModel);
        if (model == 441 || model == kToyHeli || model == 564) seen.z += 0.5f;
        mem::fn<void(__fastcall*)(uintptr_t, Vec*, const Vec*)>(off::kFnCamCollision)(camera, source, &seen);
        const int kind = field<int32_t>(v, off::kVehicleKind);
        if ((kind == off::kKindHeli || kind == off::kKindPlane) && at<float>(off::kCamCollisionNew) > 0.3f)
            mem::fn<void(__fastcall*)(uintptr_t, bool)>(off::kFnCamOverGround)(camera, false);
        mem::fn<bool(__fastcall*)(Vec*)>(off::kFnCamNeighbours)(source);
        at<uintptr_t>(off::kCamCollisionSkips) = 0;
    }
    at<uint16_t>(off::kCameraBehind) = 0;  // and in front
    mem::fn<void(__fastcall*)(uintptr_t)>(off::kFnCamVectors)(cam);
}

bool behind(uintptr_t cam, const Vec& place, bool keep_angles) {
    const uintptr_t v = field<uintptr_t>(cam, off::kCamTarget);
    if (!v || (field<uint8_t>(v, off::kEntityStatus) & 7) != off::kEntityIsVehicle) return false;
    const uintptr_t matrix = field<uintptr_t>(v, off::kEntityMatrix);
    if (!matrix) return false;

    const followcam::Car c = car_of(v, matrix);
    const int kind = field<int32_t>(v, off::kVehicleKind);
    followcam::Frame f;
    f.dt = at<float>(off::kTimeStep);
    f.step = at<int32_t>(off::kCarZoomStep);
    f.zoom = g_car_zoom.to(at<uint8_t>(off::kCarZoomScripted)    ? at<float>(off::kCarZoomOfScript)
                           : at<uint8_t>(off::kCameraComesClose) ? kCloseCarZoom
                                                                 : followcam::car_zoom(f.step, c.look));
    at<float>(off::kCarZoom) = f.zoom;  // the looks to the sides stand as far away
    f.target = place;
    const bool anew = field<uint8_t>(cam, off::kCamReset) != 0;
    f.in_front = at<uint8_t>(off::kCameraInFront) != 0;
    f.restart = anew || f.in_front || at<uint8_t>(off::kCameraBehind) != 0;
    f.drawn = at<uint8_t>(off::kCameraLeavesGarage) != 0;
    f.keep_angles = keep_angles || f.drawn;
    f.entered = at<int32_t>(off::kLastCamMode) != off::kCamModeBehindCar;
    f.remote = field<uint8_t>(v, off::kEntityStatus) >> 3 == off::kStatusRemote;
    if (field<int16_t>(v, off::kEntityModel) == kToyHeli) f.more_pitch = kToyHeliPitch;
    float& fov = field<float>(cam, off::kCamFov);
    fov = widened(fov, anew, c, kind, f.dt);

    followcam::State& s = g_state;
    const bool controls = controls_on();
    const float mouse_x = at<float>(off::kMouseMoved), mouse_y = at<float>(off::kMouseMoved + 4);
    if (controls && (mouse_x != 0 || mouse_y != 0) && !mouse_elsewhere(v, c.four_wheels)) {
        const float a_step = kTurn * kInVehicle * fov / kFov;
        f.turned = true;
        f.turn = mouse_x * a_step;
        f.tilt = mouse_y * a_step;
    }
    const float hold = s.hold;
    if (!controls) s.hold = 0;  // the mouse is not looked at at all, and the camera goes its way

    s.alpha = field<float>(cam, off::kCamAlpha);
    s.alpha_speed = field<float>(cam, off::kCamAlphaSpeed);
    s.beta = field<float>(cam, off::kCamBeta);
    s.beta_speed = field<float>(cam, off::kCamBetaSpeed);
    s.trail[0] = field<Vec>(cam, off::kCamTrail);
    s.trail[1] = field<Vec>(cam, off::kCamTrail + sizeof(Vec));
    const Vec before = s.trail[0];
    const followcam::View view = followcam::behind_car(s, c, f);
    if (!controls) s.hold = hold;

    if (f.restart) {
        field<uint8_t>(cam, off::kCamReset) = 0;
        field<uint8_t>(cam, off::kCamFollows) = 1;
        field<float>(cam, off::kCamBetaMost) = 1000;
        field<uint32_t>(cam, off::kCamResetAt) = at<uint32_t>(off::kTimeMs);
        field<int32_t>(cam, off::kCamResetCount) = 0;
    }
    field<float>(cam, off::kCamAlpha) = s.alpha;
    field<float>(cam, off::kCamAlphaSpeed) = s.alpha_speed;
    field<float>(cam, off::kCamBeta) = s.beta;
    field<float>(cam, off::kCamBetaSpeed) = s.beta_speed;
    field<Vec>(cam, off::kCamView) = view.front;
    field<Vec>(cam, off::kCamSource) = view.source;
    field<Vec>(cam, off::kCamLooksAt) = view.target;
    field<Vec>(cam, off::kCamTrail) = s.trail[0];
    field<Vec>(cam, off::kCamTrail + sizeof(Vec)) = s.trail[1];
    field<Vec>(cam, off::kCamTrailBefore) = f.restart ? s.trail[0] : before;
    finish(cam, v, c, view.target);
    return true;
}

bool guarded_behind(uintptr_t cam, const Vec& place, bool keep_angles) {
    __try {
        return behind(cam, place, keep_angles);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_car_off = true;
        SLOG("camera: behind vehicles it is the game's from now on, ours failed with %08lX", GetExceptionCode());
        return false;
    }
}

void __fastcall hk_car(uintptr_t cam, const Vec* target, float orientation, float speed_var, float speed_wanted,
                       bool keep_angles) {
    if (g_online && !g_car_off && device() == kMouse && guarded_behind(cam, *target, keep_angles)) return;
    o_car(cam, target, orientation, speed_var, speed_wanted, keep_angles);
}

// On foot the game's own code does as the old one did once its additions are gone (off::kPedCameraIdeas): it gets the
// old zoom and pitch, and with a mouse nothing but the mouse turns the view.
void __fastcall hk_ped(uintptr_t cam, const Vec* target, float orientation, float speed_var, float speed_wanted,
                       bool keep_angles) {
    if (!g_online) {
        o_ped(cam, target, orientation, speed_var, speed_wanted, keep_angles);
        return;
    }
    const bool interior = at<int32_t>(off::kCurrentArea) != 0;
    const int step = at<int32_t>(off::kPedZoomStep);
    at<float>(off::kPedZoom) = g_ped_zoom.to(at<uint8_t>(off::kPedZoomScripted)    ? at<float>(off::kPedZoomOfScript)
                                             : at<uint8_t>(off::kCameraComesClose) ? kClosePedZoom
                                                                                   : followcam::ped_zoom(step));
    float* const row = &at<float>(off::kPedCamera) + (interior ? off::kPedCameraRow : 0);
    row[off::kPedCameraPitch] = followcam::ped_pitch(step, interior);
    if (device() != kMouse || !controls_on()) {
        o_ped(cam, target, orientation, speed_var, speed_wanted, keep_angles);
        return;
    }
    constexpr int kByItself[] = {off::kPedCameraTurnMost, off::kPedCameraSwing, off::kPedCameraSwingMost};
    float kept[std::size(kByItself)];
    for (size_t i = 0; i < std::size(kByItself); ++i) kept[i] = std::exchange(row[kByItself[i]], 0.0f);
    float& mouse_y = at<float>(off::kMouseMoved + 4);
    const float moved = mouse_y;
    at<uint8_t>(off::kPedCameraDirect) = 1;
    mouse_y = moved * kTiltOfGame;
    o_ped(cam, target, orientation, speed_var, speed_wanted, keep_angles);
    mouse_y = moved;
    for (size_t i = 0; i < std::size(kByItself); ++i) row[kByItself[i]] = kept[i];
}

// San Andreas turns the body of the player who aims to the cross in the same moment (0x522BA0). This game only says
// where it is to look, and with one's back to the cross that took a quarter of a second.
void __fastcall hk_aim(uintptr_t cam, const Vec* target, float orientation, float speed_var, float speed_wanted) {
    const uintptr_t me = g_online ? ped::local() : 0;
    if (!me || ped::in_vehicle(me)) {
        o_aim(cam, target, orientation, speed_var, speed_wanted);
        return;
    }
    float& wanted = field<float>(me, off::kPedHeadingTarget);
    const float before = wanted, marked = before + kFullTurn;  // the same way: it shows whether the game says anything
    wanted = marked;
    o_aim(cam, target, orientation, speed_var, speed_wanted);
    if (wanted == marked)
        wanted = before;
    else
        ped::set_heading(me, std::remainder(wanted, kFullTurn));
}

void __fastcall hk_fov(float fov, bool cutscene) {
    const float aspect = at<float>(off::kAspect);
    if (!g_online || cutscene || !(aspect > 0)) {
        o_fov(fov, cutscene);
        return;
    }
    static const float own = at<float>(off::kNearPlane);
    const float across = followcam::wide_angle(fov, aspect);
    at<float>(off::kFov) = across;
    at<float>(off::kNearPlane) = followcam::nearest_drawn(own, across, aspect);
}

// The vehicle that is no wall: the one the camera follows, or the one the player on foot is getting into.
uintptr_t own_vehicle() {
    if (const uintptr_t followed = at<uintptr_t>(off::kCamCollisionSkips)) return followed;
    const uintptr_t me = ped::local();
    if (!me) return 0;
    const uintptr_t into = ped::task_vehicle(me, off::kTaskEnterAsDriver);
    return into ? into : ped::task_vehicle(me, off::kTaskEnterAsPassenger);
}

// Beyond the edge of the map the game finds nothing that the camera could not go through. SA-MP looks among the server's
// objects itself there (samp.dll 0.3.7-R1 0xa0c7e, 0xf930) and then among the vehicles but the own one (0x1b330, 0x9b320).
bool beyond_the_map(const Ball* from, const Ball* to) {
    constexpr float kObjectsWithin = 200, kVehiclesWithin = 300;
    const auto one = mem::fn<GathersOneFn>(off::kFnCamGathersEntity);
    static std::vector<uintptr_t> objects;
    const ped::Vec3 at = {to->middle.x, to->middle.y, to->middle.z};
    objects::walls(at, kObjectsWithin, objects);
    bool found = false;
    for (const uintptr_t object : objects) found |= one(from, to, object);
    if (found || vehicles::pass_each_other()) return found;
    const uintptr_t own = own_vehicle();
    for (const vehicles::Nearby& v : vehicles::around(at, kVehiclesWithin))
        if (const uintptr_t vehicle = vehicles::find(v.id); vehicle && vehicle != own) found |= one(from, to, vehicle);
    return found;
}

bool guarded_beyond(const Ball* from, const Ball* to) {
    static bool off = false;
    if (off) return false;
    __try {
        return beyond_the_map(from, to);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        off = true;
        SLOG("camera: beyond the map it goes through everything, ours failed with %08lX", GetExceptionCode());
        return false;
    }
}

bool __fastcall hk_gathers(const Ball* from, const Ball* to) {
    if (o_gathers(from, to)) return true;
    const bool beyond = std::fabs(to->middle.x) >= off::kMapEnds || std::fabs(to->middle.y) >= off::kMapEnds;
    return g_online && beyond && guarded_beyond(from, to);
}

struct Called {
    const char* name;
    uintptr_t rva;
    const char* signature;
};
constexpr Called kCalled[] = {
    {"camera: kind of collision", off::kFnCamCollisionKind, off::kSigCamCollisionKind},
    {"camera: collision with a vehicle", off::kFnCamCollisionCar, off::kSigCamCollisionCar},
    {"camera: collision", off::kFnCamCollision, off::kSigCamCollision},
    {"camera: over the ground", off::kFnCamOverGround, off::kSigCamOverGround},
    {"camera: neighbours", off::kFnCamNeighbours, off::kSigCamNeighbours},
    {"camera: vectors", off::kFnCamVectors, off::kSigCamVectors},
    {"box of an entity", off::kFnEntityBox, off::kSigEntityBox},
    {"look of a vehicle", off::kFnVehicleLook, off::kSigVehicleLook},
};

}  // namespace

void install() {
    bool all = true;
    for (const Called& c : kCalled) all &= hooks::check(c.name, &at<uint8_t>(c.rva), c.signature);
    if (all)
        hooks::attach("CCam::Process_FollowCar", &at<uint8_t>(off::kFnFollowCar), off::kSigFollowCar,
                      reinterpret_cast<void*>(&hk_car), reinterpret_cast<void**>(&o_car));
    if (hooks::attach("CCam::Process_FollowPed", &at<uint8_t>(off::kFnFollowPed), off::kSigFollowPed,
                      reinterpret_cast<void*>(&hk_ped), reinterpret_cast<void**>(&o_ped)))
        for (const off::CodePatch& p : off::kPedCameraIdeas)
            hooks::patch("camera on foot", &at<uint8_t>(p.rva), p.signature, p.bytes, p.size);
    for (const off::CodePatch& p : off::kWatchedPoint)
        hooks::patch("the point the camera watches", &at<uint8_t>(p.rva), p.signature, p.bytes, p.size);
    hooks::attach("CCam::Process_AimWeapon", &at<uint8_t>(off::kFnAimView), off::kSigAimView,
                  reinterpret_cast<void*>(&hk_aim), reinterpret_cast<void**>(&o_aim));
    if (hooks::check("camera: collision with one thing", &at<uint8_t>(off::kFnCamGathersEntity), off::kSigCamGathersEntity))
        hooks::attach("CCollision::BuildCacheOfCameraCollision", &at<uint8_t>(off::kFnCamGathers), off::kSigCamGathers,
                      reinterpret_cast<void*>(&hk_gathers), reinterpret_cast<void**>(&o_gathers));
    hooks::attach("Draw::SetFOV", &at<uint8_t>(off::kFnSetFov), off::kSigSetFov, reinterpret_cast<void*>(&hk_fov),
                  reinterpret_cast<void**>(&o_fov));
}

void update() { g_online = true; }

}  // namespace sampde::sacamera
