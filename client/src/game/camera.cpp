#include "game/camera.h"

#include <windows.h>

#include <deque>
#include <functional>

#include "game/arrival.h"
#include "game/car.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/vehicles.h"
#include "log.h"
#include "net/messages.h"

namespace sampde::camera {
namespace {

namespace msg = net::msg;

constexpr ULONGLONG kFindTargetMs = 10000;  // the one to spectate may still be on its way to us
constexpr int kGlide = 1, kJumpCut = 2;  // CAMERA_MOVE, CAMERA_CUT

// Camera modes of the game (eCamMode).
constexpr int kModeFollowPed = 4;
constexpr int kModeFixed = 15;
constexpr int kModeBehindCar = 18;

struct Target {
    enum class Kind { None, Player, Vehicle, Object } kind = Kind::None;
    int id = -1;
    int mode = 1;          // SPECTATE_MODE_*: 1 normal, 2 fixed, 3 side
    int32_t attached = -1; // the handle the camera follows now
    ULONGLONG since = 0;
    bool told = false;
};

std::deque<std::function<void()>> g_orders;
bool g_spectating = false;
Target g_target;
ULONGLONG g_flies_until = 0;

void order(std::function<void()> f) { g_orders.push_back(std::move(f)); }

int32_t local_handle() { return ped::handle_of(ped::local()); }

// What SA-MP does for a server's orders, command for command (CCamera, samp.dll 0.3.7-R1 0x98f30 to 0x991d0). A camera
// that flies does so whatever the camera's mode is, and stays where it ends until something takes it back.
void stop_flight() {
    g_flies_until = 0;
    native::Command(0x0925).run();  // camera_reset_new_scriptables
}

void fly(const msg::Vec& from, const msg::Vec& to, int ms) {
    stop_flight();
    native::Command(0x0930).i(1).run();  // camera_persist_pos
    native::Command(0x0936).f(from.x).f(from.y).f(from.z).f(to.x).f(to.y).f(to.z).i(ms).i(1).run();  // camera_set_vector_move
}

void turn(const msg::Vec& from, const msg::Vec& to, int ms) {
    native::Command(0x092F).i(1).run();  // camera_persist_track
    native::Command(0x0920).f(from.x).f(from.y).f(from.z).f(to.x).f(to.y).f(to.z).i(ms).i(1).run();  // camera_set_vector_track
}

void behind_player() {
    native::Command(0x0930).i(0).run();
    stop_flight();
    native::Command(0x0373).run();  // set_camera_behind_player
    native::Command(0x02EB).run();  // restore_camera_jumpcut
}

// An object carries the camera. Once it is gone, the camera stays where it was.
void follow_object(Target& t) {
    const uintptr_t object = objects::find(t.id);
    const uintptr_t matrix = object ? mem::field<uintptr_t>(object, off::kEntityMatrix) : 0;
    msg::Vec at;
    if (matrix) {
        const ped::Vec3 p = mem::field<ped::Vec3>(matrix, 0x30);
        at = {p.x, p.y, p.z};
    } else {
        objects::Place place;
        if (!objects::place(t.id, place)) {
            t = Target();
            return;
        }
        at = {place.position.x, place.position.y, place.position.z};
    }
    fly(at, at, 100);
}

void hide_player(bool hide) {
    const int32_t me = local_handle();
    if (me < 0) return;
    native::Command(0x01B4).i(0).i(!hide).run();     // set_player_control
    native::Command(0x0337).i(me).i(!hide).run();    // set_char_visible
    native::Command(0x04D7).i(me).i(hide).run();     // freeze_char_position
    native::Command(0x0619).i(me).i(!hide).run();    // set_char_collision
}

// Points the camera at whoever is spectated; again whenever its ped or vehicle is a new one.
void follow_target() {
    Target& t = g_target;
    if (t.kind == Target::Kind::None) return;
    int32_t handle = -1;
    uintptr_t target = 0;
    if (t.kind == Target::Kind::Player) {
        target = online::ped_of(t.id);
        if (target) handle = ped::handle_of(target);
    } else if ((target = vehicles::find(t.id)) != 0) {
        handle = car::handle_of(target);
    }
    if (handle < 0) {
        if (!t.told && GetTickCount64() - t.since > kFindTargetMs) {
            SLOG("camera: the %s to spectate (%d) is not here", t.kind == Target::Kind::Player ? "player" : "vehicle",
                 t.id);
            t.told = true;
        }
        return;
    }
    // Our hidden player goes along: the game loads the world around it.
    if (const uintptr_t me = ped::local(); me && handle >= 0) {
        const ped::Vec3 at = t.kind == Target::Kind::Player ? ped::position(target) : car::position(target);
        ped::set_position(me, {at.x, at.y, at.z - 1.0f});
    }
    if (handle == t.attached) return;
    t.attached = handle;
    native::Command(0x0930).i(0).run();
    stop_flight();
    const bool fixed = t.mode == 2;
    if (t.kind == Target::Kind::Player)
        native::Command(0x0159).i(handle).i(fixed ? kModeFixed : kModeFollowPed).i(kJumpCut).run();  // point_camera_at_char
    else
        native::Command(0x0158).i(handle).i(fixed ? kModeFixed : kModeBehindCar).i(kJumpCut).run();  // point_camera_at_car
}

}  // namespace

void reset() {
    g_orders.clear();
    g_target = Target();
    g_flies_until = 0;
    if (g_spectating) order([] { hide_player(false); });
    g_spectating = false;
}

bool on_event(const net::GameEvent& e) {
    using K = net::GameEvent::Kind;
    switch (e.kind) {
    case K::CameraPos: {
        const float x = e.f[0], y = e.f[1], z = e.f[2];
        order([x, y, z] {
            g_target = Target();
            stop_flight();
            native::Command(0x015F).f(x).f(y).f(z).f(0).f(0).f(0).run();  // set_fixed_camera_position
        });
        return true;
    }
    case K::CameraLookAt: {
        const float x = e.f[0], y = e.f[1], z = e.f[2];
        const int cut = e.i[0] == kGlide ? kGlide : kJumpCut;
        order([x, y, z, cut] {
            if (g_target.kind == Target::Kind::Object) g_target = Target();
            stop_flight();
            native::Command(0x0160).f(x).f(y).f(z).i(cut).run();  // point_camera_at_point
        });
        return true;
    }
    case K::CameraBehind:
        order([] {
            g_target = Target();
            behind_player();
        });
        return true;
    default:
        return false;
    }
}

bool on_rpc(uint8_t id, net::BitStream in) {
    switch (id) {
    case msg::InterpolateCamera::kId: {
        msg::InterpolateCamera m;
        if (!m.read(in)) return true;
        const int time = static_cast<int>(m.time);
        if (time <= 0) return true;
        if (m.position) arrival::camera_flight();
        order([m, time] {
            if (g_target.kind == Target::Kind::Object) g_target = Target();
            if (m.position) {
                fly(m.from, m.to, time);
                g_flies_until = GetTickCount64() + static_cast<ULONGLONG>(time);
            } else {
                turn(m.from, m.to, time);
            }
        });
        return true;
    }
    case msg::CameraOnObject::kId: {
        msg::CameraOnObject m;
        if (!m.read(in)) return true;
        order([id = static_cast<int>(m.object)] {
            objects::Place place;
            if (!objects::place(id, place)) return;
            g_target = Target();
            g_target.kind = Target::Kind::Object;
            g_target.id = id;
        });
        return true;
    }
    case msg::Spectating::kId: {
        msg::Spectating m;
        if (!m.read(in)) return true;
        const bool on = m.on != 0;
        if (on == g_spectating) return true;
        g_spectating = on;
        g_target = Target();
        order([on] {
            hide_player(on);
            if (!on) behind_player();
        });
        return true;
    }
    case msg::SpectatePlayer::kId:
    case msg::SpectateVehicle::kId: {
        Target t;
        if (id == msg::SpectatePlayer::kId) {
            msg::SpectatePlayer m;
            if (!m.read(in)) return true;
            t.kind = Target::Kind::Player;
            t.id = m.player;
            t.mode = m.mode;
        } else {
            msg::SpectateVehicle m;
            if (!m.read(in)) return true;
            t.kind = Target::Kind::Vehicle;
            t.id = m.vehicle;
            t.mode = m.mode;
        }
        t.since = GetTickCount64();
        order([t] { g_target = t; });
        return true;
    }
    default:
        return false;
    }
}

void spawn() {
    order([] {
        if (!g_spectating) g_target = Target();
        behind_player();
    });
}

void run(bool spawning) {
    if (spawning) return;
    while (!g_orders.empty()) {
        const std::function<void()> f = std::move(g_orders.front());
        g_orders.pop_front();
        f();
    }
    if (g_target.kind == Target::Kind::Object) follow_object(g_target);
    else if (g_spectating) follow_target();
}

bool spectating() { return g_spectating; }
bool flies() { return GetTickCount64() < g_flies_until; }

ped::Vec3 position() {
    const uintptr_t m = mem::at<uintptr_t>(off::kCamera + off::kEntityMatrix);
    return m ? mem::field<ped::Vec3>(m, 0x30) : ped::Vec3();
}

}  // namespace sampde::camera
