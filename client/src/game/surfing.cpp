#include "game/surfing.h"

#include <windows.h>

#include <cmath>

#include "debuglog.h"
#include "game/car.h"
#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/remote.h"
#include "game/vehicles.h"
#include "hooks.h"
#include "log.h"
#include "net/clock.h"

namespace sampde::surfing {
namespace {

using mem::field;
using net::Surf;
using ped::Vec3;

constexpr double kTickUs = 20000;
constexpr float kLookFrom = 0.25f, kLookTo = 1.75f;  // metres below the middle of the player, samp.dll 0xa72d0
constexpr float kNear = 30.0f;                       // and no vehicle whose middle is farther off
constexpr int kFlatWagon = 569, kPassengerWagon = 570;
// What the player does with its legs all the same: the first two places of its tasks, see task_in.
constexpr int kFallsOver = 208, kJumps = 211;        // TASK_COMPLEX_FALL_AND_GET_UP, TASK_COMPLEX_JUMP
constexpr int kGetsIn[] = {700, 701, 712, 713, 704};  // as a passenger, as the driver, each also timed; and out

aboard::Own g_own;

double now_ticks() { return static_cast<double>(net::now_us()) / kTickUs; }

uintptr_t find(int on) { return on <= 0 ? 0 : on < Surf::kObjects ? vehicles::find(on) : objects::find(on - Surf::kObjects); }

// Vehicles and objects have their matrix and their speeds at the same places.
aboard::Pose pose_of(uintptr_t thing) { return {now_ticks(), car::position(thing), car::rotation(thing)}; }

Vec3 speed_there(uintptr_t thing, const Vec3& place) {
    const Vec3 v = car::speed(thing), t = car::turn_speed(thing), at = car::position(thing);
    const Vec3 r = {place.x - at.x, place.y - at.y, place.z - at.z};
    return {v.x + t.y * r.z - t.z * r.y, v.y + t.z * r.x - t.x * r.z, v.z + t.x * r.y - t.y * r.x};
}

// The vehicle or the object right under the player's feet.
uintptr_t under_feet(const Vec3& p) {
    // bool CWorld::ProcessLineOfSight(a, b, CColPoint& hit, CEntity*& what, buildings, vehicles, peds, objects, dummies,
    //                                 see_through, camera, shoot_through, ?)
    using Fn = bool(__fastcall*)(const Vec3*, const Vec3*, float*, uintptr_t*, bool, bool, bool, bool, bool, bool, bool, bool,
                                 uintptr_t);
    alignas(16) float hit[32] = {};
    uintptr_t what = 0;
    const Vec3 from = {p.x, p.y, p.z - kLookFrom}, to = {p.x, p.y, p.z - kLookTo};
    return mem::fn<Fn>(off::kFnProcessLineOfSight)(&from, &to, hit, &what, false, true, false, true, false, false, false, false, 0) ? what : 0;
}

// Does it take along who stands on it? As in net::Surf; 0 = no. samp.dll 0x3600.
int takes_along(uintptr_t entity, const Vec3& p) {
    if (!entity) return 0;
    if (const int id = vehicles::id_of(entity); id > 0) {
        const int model = car::model(entity);
        if (!car::sitting(entity, 0) && model != kFlatWagon && model != kPassengerWagon) return 0;
        const Vec3 at = car::position(entity);
        return std::hypot(at.x - p.x, at.y - p.y, at.z - p.z) < kNear ? id : 0;
    }
    const int id = objects::id_of(entity);
    return id > 0 && objects::goes(id) ? Surf::kObjects + id : 0;
}

bool busy(uintptr_t me) {
    if (ped::task_in(me, 0) == kFallsOver) return true;
    const int task = ped::task_in(me, off::kScriptedTask);
    for (const int t : kGetsIn)
        if (t == task) return true;
    return task == kJumps;
}

void tell_of(int on, const Vec3& at) {
    static int told = 0;
    if (told >= 60) return;
    ++told;
    if (!on) DLOG("surfing: the player stands on it no more");
    else DLOG("surfing: the player stands on %s %d at %.2f %.2f %.2f", on < Surf::kObjects ? "vehicle" : "object",
              on < Surf::kObjects ? on : on - Surf::kObjects, at.x, at.y, at.z);
}

void own() {
    const uintptr_t me = ped::local();
    if (!me || !online::in_session() || ped::in_vehicle(me) || ped::dying(me)) {
        g_own.clear();
        return;
    }
    const int before = g_own.on();
    const Vec3 p = ped::position(me);
    const remote::LocalInput keys = remote::local_input();
    aboard::Own::Frame f;
    f.ms = GetTickCount64();
    f.under = takes_along(under_feet(p), p);
    f.stands = ped::standing(me);
    f.elsewhere = f.stands && field<uintptr_t>(me, off::kPedStandsOn) != find(before);
    f.moves = keys.left_right || keys.up_down || busy(me);
    const aboard::Own::Do todo = g_own.step(f);
    const uintptr_t on = find(g_own.on());
    if (!on) g_own.clear();  // the server has taken it away
    if (on && todo == aboard::Own::Do::note) g_own.at = aboard::into(pose_of(on), p);
    if (on && todo == aboard::Own::Do::put) {
        const Vec3 at = aboard::out_of(pose_of(on), g_own.at);
        ped::set_position(me, at);
        ped::set_speed(me, speed_there(on, at));
        field<Vec3>(me, off::kPhysicalTurnSpeed).z = car::turn_speed(on).z;
        ped::update_actor(me);
    }
    if (g_own.on() != before) tell_of(g_own.on(), g_own.at);
}

void everybody() {
    remote::carry();
    own();
}

bool safely() {
    __try {
        everybody();
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

using ProcessFn = void(__fastcall*)();
ProcessFn o_process = nullptr;

void __fastcall hk_process() {
    static bool failed = false;
    if (!vehicles::prepare_prototype_physics()) return;
    o_process();
    if (failed || safely()) return;
    failed = true;
    SLOG("surfing: failed, nobody is taken along any more");
}

}  // namespace

bool install() {
    return hooks::check("CWorld::ProcessLineOfSight", &mem::at<uint8_t>(off::kFnProcessLineOfSight), off::kSigProcessLineOfSight) &&
           hooks::attach("CWorld::Process", &mem::at<uint8_t>(off::kFnWorldProcess), off::kSigWorldProcess,
                         reinterpret_cast<void*>(&hk_process), reinterpret_cast<void**>(&o_process));
}

void packet(aboard::Stand& s, bool& says, const net::FootSync& f, float heading, double due, float share) {
    const aboard::Packet p = {{f.x, f.y, f.z}, {f.vx, f.vy, f.vz}, heading, f.left_right != 0 || f.up_down != 0, due, share};
    if (!f.surf.on) {
        if (s.told) s = {};
        vehicles::boarded(s, p, says);  // no version of SA-MP tells of those on the trailer of a truck
        return;
    }
    if (!says) DLOG("surfing: a packet says that its player stands on %d", f.surf.on);
    says = true;
    aboard::Pose then;
    if (f.surf.on < Surf::kObjects ? !vehicles::was(f.surf.on, due - aboard::kUsuallyBehind, then) : !find(f.surf.on)) {
        s = {};  // it is not here (yet)
        return;
    }
    if (f.surf.on >= Surf::kObjects) then = pose_of(find(f.surf.on));
    aboard::told(s, f.surf.on, then, {f.surf.x, f.surf.y, f.surf.z}, p);
}

bool carries(const aboard::Stand& s) { return s.on > 0 && (s.told ? find(s.on) != 0 : vehicles::carries(s.on)); }

aboard::Place place(aboard::Stand& s, const Vec3& here) {
    const uintptr_t thing = find(s.on);
    if (!thing) return {here, {}, 0};
    return aboard::place(s, pose_of(thing), car::speed(thing), car::turn_speed(thing), here, mem::at<float>(off::kTimeStep));
}

Vec3 speed_at(const aboard::Stand& s, const Vec3& here) {
    const uintptr_t thing = find(s.on);
    return thing ? speed_there(thing, here) : Vec3{};
}

int on() { return g_own.on(); }

uintptr_t thing() { return find(g_own.on()); }

net::Surf told() {
    if (!g_own.on()) return {};
    return {static_cast<uint16_t>(g_own.on()), g_own.at.x, g_own.at.y, g_own.at.z};
}

void let_go() { g_own.clear(); }

}  // namespace sampde::surfing
