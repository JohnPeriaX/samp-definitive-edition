#include "game/arrival.h"

#include <windows.h>

#include <cmath>

#include "game/camera.h"
#include "game/car.h"
#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/ped.h"
#include "game/streamer.h"
#include "game/worldmap.h"
#include "log.h"
#include "ui/curtain.h"
#include "ui/loading.h"

namespace sampde::arrival {
namespace {

using ped::Vec3;

constexpr float kMove = 100.0f;         // metres: less than that is no other place
constexpr float kAtPlace = 15.0f;       // the player, on the flat, of where it was put
constexpr float kViewOfPlayer = 60.0f;  // the camera, of the player it follows
constexpr float kObjects = 100.0f;      // the server's objects this near are waited for
constexpr uint64_t kJoinLeast = 500;    // the first orders of a server come one after the other
constexpr uint64_t kCameraMost = 2500;

Gate g_gate;
struct {
    int area = -1;         // the interior ordered, -1: none was
    bool placed = false;   // the place ordered
    Vec3 place;
    bool fixed = false;    // the camera is not at the player
    unsigned round = 0;    // of the map's streaming at the last sign
    const char* why = "";
} g_to;

float flat(const Vec3& a, const Vec3& b) { return std::hypot(a.x - b.x, a.y - b.y); }
float apart(const Vec3& a, const Vec3& b) { return std::hypot(flat(a, b), a.z - b.z); }

void sign(const char* why, bool dark = false, uint64_t least = 0, uint64_t most = Gate::kMost) {
    const bool first = !g_gate.waiting();
    if (first) g_to = {};
    if (!g_gate.begin(GetTickCount64(), least, most)) return;
    if (first) {
        g_to.why = why;
        curtain::close(dark);
    }
    g_to.round = worldmap::last_round().number;
}

void view_jumped() { sign("the view"); }

void placed(const char* why, float x, float y, float z) {
    const uintptr_t me = ped::local();
    const Vec3 to{x, y, z};
    if (!g_gate.waiting() && (!me || apart(ped::position(me), to) < kMove)) return;
    sign(why);
    g_to.placed = true;
    g_to.place = to;
    g_to.fixed = false;
}

Gate::Look look() {
    Gate::Look l;
    const worldmap::Round& map = worldmap::last_round();
    const uintptr_t me = ped::local();
    const Vec3 view{map.at[0], map.at[1], map.at[2]};
    const bool followed = me && !g_to.fixed && !camera::spectating();
    l.there = map.number - g_to.round >= 2 && (g_to.area < 0 || map.area == g_to.area) &&
              (!g_to.placed || !me || flat(ped::position(me), g_to.place) < kAtPlace) &&
              (!followed || !g_to.placed || apart(ped::position(me), view) < kViewOfPlayer);
    const bool near_player = followed && apart(ped::position(me), view) < kViewOfPlayer;
    l.map = map.coming == 0 && map.room;
    l.objects = (!near_player || car::ground_loaded(me)) && !objects::waiting_near(view, kObjects);
    l.coarse = l.there && l.map && l.objects ? streamer::coarse() : 0;
    l.flies = camera::flies();
    return l;
}

void hurry(bool on) {
    worldmap::hurry(on);
    objects::hurry(on);
    streamer::hurry(on);
}

void show() {
    curtain::open();
    const Gate::Took& t = g_gate.took();
    SLOG("arrival: %s: there after %d ms, the map %d, the objects %d, shown after %d%s", g_to.why, t.there, t.map, t.objects,
         t.all, t.in_vain ? ", not everything was there" : "");
}

}  // namespace

void install() { worldmap::on_jump(&view_jumped); }

void on_event(const net::GameEvent& e, bool in_world) {
    using K = net::GameEvent::Kind;
    switch (e.kind) {
    case K::Joined:
        sign("the join", true, kJoinLeast);
        break;
    case K::SetInterior: {
        const int now = g_gate.waiting() && g_to.area >= 0 ? g_to.area : mem::at<int32_t>(off::kCurrentArea);
        if (e.i[0] == now) break;
        sign("an interior");
        g_to.area = e.i[0];
        break;
    }
    case K::SetPos:
        if (in_world) placed("a place", e.f[0], e.f[1], e.f[2]);
        break;
    case K::Spawn:
        placed("a spawn", e.spawn.x, e.spawn.y, e.spawn.z);
        break;
    case K::CameraPos:
        if (!g_gate.waiting() && apart(camera::position(), {e.f[0], e.f[1], e.f[2]}) < kMove) break;
        sign("the camera", false, 0, kCameraMost);
        g_to.fixed = true;
        break;
    case K::CameraBehind:
        g_to.fixed = false;
        break;
    default:
        break;
    }
}

void update() {
    curtain::watch(online::in_session());
    hurry(g_gate.waiting() || loading::covering());
    streamer::fit_pool();
    if (g_gate.waiting() && g_gate.look(GetTickCount64(), look())) show();
}

void camera_flight() {
    if (!g_gate.waiting() || !g_to.fixed || g_to.placed || g_to.area >= 0) return;
    g_gate.stop(GetTickCount64());
    curtain::open();
    SLOG("arrival: scripted camera flight, show the moving view");
}

void reset() {
    g_gate.stop(GetTickCount64());
    curtain::open();
}

}  // namespace sampde::arrival
