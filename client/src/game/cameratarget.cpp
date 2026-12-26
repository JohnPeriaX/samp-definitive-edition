#include "game/cameratarget.h"

#include <windows.h>

#include <algorithm>
#include <cmath>

#include "game/actors.h"
#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/pool.h"
#include "game/vehicles.h"
#include "game/world.h"
#include "log.h"
#include "net/messages.h"
#include "settings.h"

namespace sampde::cameratarget {
namespace {

using mem::field;
using net::CameraTarget;
using ped::Vec3;

constexpr float kFrom = 1, kTo = 70;              // metres along the camera's way
constexpr float kThings = 40, kPeople = 20;       // how far away objects and vehicles, players and actors may be
constexpr float kPersonBall = 1.5f;               // around a ped's middle
constexpr int kInvisibleModel = 19300;            // SA-MP's "blankmodel"
constexpr uint32_t kEveryMs = 50;

bool g_asked = false, g_failed = false;
CameraTarget g_told;
std::vector<Note> g_notes;
uint32_t g_looked_at = 0;

float apart(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

Vec3 place_of(uintptr_t entity) {
    const uintptr_t matrix = field<uintptr_t>(entity, off::kEntityMatrix);
    return matrix ? field<Vec3>(matrix, 0x30) : Vec3{1e6f, 1e6f, 1e6f};
}

// The first thing in the way, `to` moves to where it is; 0: the way is free.
uintptr_t in_the_way(const Vec3& from, Vec3& to, bool buildings, bool things, bool objects) {
    // bool CWorld::ProcessLineOfSight(a, b, CColPoint& hit, CEntity*& what, buildings, vehicles, peds, objects, dummies,
    //                                 see_through, camera, shoot_through, ?)
    using Fn = bool(__fastcall*)(const Vec3*, const Vec3*, uint8_t*, uintptr_t*, bool, bool, bool, bool, bool, bool, bool, bool,
                                 uintptr_t);
    alignas(16) uint8_t point[off::kColPointSize] = {};  // the place comes first
    uintptr_t what = 0;
    if (!mem::fn<Fn>(off::kFnProcessLineOfSight)(&from, &to, point, &what, buildings, things, false, objects, false, false, false,
                                                 false, 0))
        return 0;
    to = *reinterpret_cast<const Vec3*>(point);
    return what;
}

struct Found {
    int id = -1;
    float away = 1e9f;
    Vec3 at;
    void nearer(int other, float distance, const Vec3& place) {
        if (other >= 0 && distance < away) *this = {other, distance, place};
    }
};

uint16_t told(const Found& f, const char* what) {
    if (f.id < 0) return 0xFFFF;
    char text[64];
    snprintf(text, sizeof(text), "CAMERA_TARGET_TYPE_%s: ID(%d)", what, f.id);  // SA-MP's
    g_notes.push_back({f.at, text});
    return static_cast<uint16_t>(f.id);
}

Found object_in(Vec3 from, const Vec3& to, const Vec3& way) {
    const Vec3 start = from;
    for (int i = 0; i < 4; ++i) {  // through what is not the server's
        Vec3 hit = to;
        const uintptr_t what = in_the_way(from, hit, false, false, true);
        if (!what) break;
        const Vec3 at = place_of(what);
        const float away = apart(at, start);
        const int id = field<int16_t>(what, off::kEntityModel) != kInvisibleModel && away < kThings ? objects::id_of(what) : -1;
        if (id >= 0) return {id, away, at};
        from = {hit.x + way.x * 0.05f, hit.y + way.y * 0.05f, hit.z + way.z * 0.05f};
    }
    return {};
}

Found vehicle_in(const Vec3& eye, const Vec3& from, const Vec3& to) {
    const uintptr_t mine = ped::vehicle(ped::local());
    Found found;
    for (const vehicles::Nearby& v : vehicles::around(eye, kThings)) {
        const uintptr_t car = vehicles::find(v.id);
        const uintptr_t matrix = car && car != mine ? field<uintptr_t>(car, off::kEntityMatrix) : 0;
        if (!matrix) continue;
        const uintptr_t shape = mem::fn<uintptr_t(__fastcall*)(uintptr_t)>(off::kFnEntityBox)(car);
        const Vec3 middle = field<Vec3>(shape, off::kColModelMiddle);
        float radius = field<float>(shape, off::kColModelRadius);
        radius = radius < 0.5f ? 0.75f : radius < 1 ? radius * 1.5f : radius;
        const Vec3 r = field<Vec3>(matrix, 0), f = field<Vec3>(matrix, 0x10), u = field<Vec3>(matrix, 0x20), p = field<Vec3>(matrix, 0x30);
        const Vec3 at = {p.x + r.x * middle.x + f.x * middle.y + u.x * middle.z, p.y + r.y * middle.x + f.y * middle.y + u.y * middle.z,
                         p.z + r.z * middle.x + f.z * middle.y + u.z * middle.z};
        if (meets(from, to, at, radius)) found.nearer(v.id, apart(p, from), p);
    }
    return found;
}

void people_in(const Vec3& eye, const Vec3& from, const Vec3& to, Found& player, Found& actor) {
    const pool::Pool* peds = mem::at<pool::Pool*>(off::kPedPool);
    const uintptr_t me = ped::local();
    for (int32_t i = 0; peds && i < peds->size; ++i) {
        const uintptr_t p = reinterpret_cast<uintptr_t>(peds->objects) + static_cast<uintptr_t>(i) * off::kPedSize;
        if (peds->flags[i] & 0x80 || p == me) continue;
        const Vec3 at = ped::position(p);
        if (apart(at, eye) >= kPeople || !meets(from, to, at, kPersonBall)) continue;
        const int who = online::player_of(p);
        player.nearer(who, apart(at, from), at);
        if (who < 0) actor.nearer(actors::id_of(p), apart(at, from), at);
    }
}

void look(CameraTarget& t) {
    const uintptr_t cam = std::min<uint8_t>(mem::at<uint8_t>(off::kCameraActiveCam), 2) * off::kCamSize;
    const Vec3 way = mem::at<Vec3>(off::kCamFront + cam), eye = mem::at<Vec3>(off::kCamPlace + cam);
    const float length = way.x * way.x + way.y * way.y + way.z * way.z;
    if (!(length > 0.5f && length < 1.4f) || !(std::fabs(eye.x) < 20000 && std::fabs(eye.y) < 20000 && std::fabs(eye.z) < 20000)) return;
    const Vec3 from = {eye.x + way.x * kFrom, eye.y + way.y * kFrom, eye.z + way.z * kFrom};
    const Vec3 end = {eye.x + way.x * kTo, eye.y + way.y * kTo, eye.z + way.z * kTo};

    Vec3 to = end;
    in_the_way(from, to, true, false, false);
    t.object = told(object_in(from, to, way), "OBJECT");
    to = end;
    in_the_way(from, to, true, false, true);
    t.vehicle = told(vehicle_in(eye, from, to), "VEHICLE");
    to = end;
    in_the_way(from, to, true, true, true);
    Found player, actor;
    people_in(eye, from, to, player, actor);
    t.player = told(player, "PLAYER");
    t.actor = told(actor, "ACTOR");
}

bool looked(CameraTarget& t) {
    __try {
        look(t);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

bool on_rpc(uint8_t id, net::BitStream in) {
    if (id != net::msg::CameraTargeting::kId) return false;
    net::msg::CameraTargeting m;
    if (m.read(in)) g_asked = m.on;
    return true;
}

void reset() {
    g_asked = false;
    g_told = {};
    g_notes.clear();
}

void update(net::Session& server) {
    const uint32_t now = world::time_ms();
    const bool shown = settings::get(settings::Key::CameraTarget) != 0;
    if (g_failed || (!g_asked && !shown)) {
        g_notes.clear();
        return;
    }
    if (now - g_looked_at < kEveryMs) return;
    g_looked_at = now;
    g_notes.clear();
    CameraTarget t;
    if (!looked(t)) {
        g_failed = true;
        SLOG("cameratarget: it failed with an exception, the server hears no more of it");
        t = {};
    }
    if (!shown) g_notes.clear();
    if (g_asked && t != g_told) {
        g_told = t;
        server.send_camera_target(t);
    }
}

const std::vector<Note>& notes() { return g_notes; }

}  // namespace sampde::cameratarget
