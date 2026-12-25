#include "game/riders.h"

#include "debuglog.h"
#include "game/car.h"
#include "game/driveby.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/vehicles.h"
#include "log.h"

namespace sampde::riders {
namespace {

using mem::field;
using ped::Vec3;

constexpr uint64_t kEnterLate = 1200 * kMs;    // how long our copy may still climb in when its owner sits
constexpr uint64_t kLeaveMax = 2500 * kMs;
constexpr uint64_t kWeSitThere = 1500 * kMs;   // the local player keeps the seat so long
constexpr int kParachute = 46;

uintptr_t* task_slot(uintptr_t ped, int slot) {
    const uintptr_t mind = field<uintptr_t>(ped, off::kPedIntelligence);
    return mind ? &field<uintptr_t>(mind, off::kIntelligenceTasks + static_cast<uintptr_t>(slot) * sizeof(uintptr_t)) : nullptr;
}

template <typename Fn>
Fn method(uintptr_t object, uintptr_t offset) {
    return field<Fn>(field<uintptr_t>(object, 0), offset);
}

// Also while the game has something else for it to do first: it walks round a vehicle in the way and goes on then.
bool getting_in(uintptr_t ped) {
    const uintptr_t* const slot = task_slot(ped, off::kScriptedTask);
    uintptr_t task = slot ? *slot : 0;
    for (int depth = 0; task && depth < 8; ++depth) {
        const int type = method<int32_t(__fastcall*)(uintptr_t)>(task, off::kVtTaskType)(task);
        if (type == off::kTaskEnterAsDriver || type == off::kTaskEnterAsPassenger) return true;
        task = method<uintptr_t(__fastcall*)(uintptr_t)>(task, off::kVtSubTask)(task);
    }
    return false;
}

// A shot, a blow or a reload: while one of them goes on, the game keeps the orders of scripts waiting (0x135f6b0).
void end_attack(uintptr_t ped) {
    uintptr_t* const slot = task_slot(ped, off::kAttackTask);
    if (!slot || !*slot) return;
    const uintptr_t task = *slot;
    const auto end = method<bool(__fastcall*)(uintptr_t, uintptr_t, int32_t, uintptr_t)>(task, off::kVtMakeAbortable);
    if (!end(task, ped, off::kAbortSoon, 0) && !end(task, ped, off::kAbortNow, 0)) return;
    method<void(__fastcall*)(uintptr_t, uint32_t)>(task, off::kVtDelete)(task, 1);
    *slot = 0;
}

// Its getting in is over; for the log how it went.
void done_getting(Rider& r, uintptr_t ped, const char* how, uint64_t now) {
    const Getting& g = r.getting;
    if (g.vehicle < 0) return;
    const auto ms = [&](uint64_t t) { return t > g.since ? static_cast<int>((t - g.since) / kMs) : 0; };
    DLOG("riders: ped %d and vehicle %d: %s after %d ms, asked %d times, began %s %d ms, its owner %s", ped::handle_of(ped), g.vehicle, how,
         ms(now), g.asks, g.began ? "after" : "never,", ms(g.began), g.said ? "said so" : "never said so");
    r.getting = {};
}

bool getting_out(uintptr_t ped) { return ped::task_vehicle(ped, off::kTaskLeaveVehicle) != 0; }

void stop_driving(const Rider& r) {
    if (r.vehicle >= 0 && r.seat == 0) vehicles::undriven(r.vehicle);
}

// True: the game is busy with it.
bool work_on_leaving(Rider& r, uintptr_t ped, const Vec3& where, uint64_t now) {
    const uintptr_t in = ped::vehicle(ped);
    const uint64_t t = now - r.leave_us;
    if (in && !r.started) {
        leave(ped, in);
        r.started = true;
        return true;
    }
    if (t < kLeaveMax && (getting_out(ped) || (in && t < kBegins))) return true;
    if (in) car::take_out(ped, where);
    r.leaving = false;
    return false;
}

bool work_on_entering(Rider& r, uintptr_t ped, uint64_t now) {
    if (too_long(r.getting, now)) {
        done_getting(r, ped, "given up", now);
        return false;
    }
    const uintptr_t c = vehicles::find(r.getting.vehicle), in = ped::vehicle(ped);
    if (in && in != c) return false;  // out of the other one first
    switch (next(r.getting, c != 0, getting_in(ped), in && in == c, now)) {
    case Step::ask:
        end_attack(ped);
        if (r.getting.asks > 1) native::Command(0x0792).i(ped::handle_of(ped)).run();  // clear_char_tasks_immediately
        enter(ped, c, r.getting.as_passenger ? kNearestSeat : 0, static_cast<int>(kLongest / kMs));
        return true;
    case Step::wait: return true;
    default: return false;
    }
}

bool work_on_seat(Rider& r, uintptr_t ped, const Vec3& where, uint64_t now) {
    const uintptr_t c = vehicles::find(r.vehicle);
    if (!c) return true;  // it is still loading
    const bool climbs = getting_in(ped);
    if (!climbs && car::seat_of(c, ped) == r.seat) {
        done_getting(r, ped, "in its seat", now);
        return false;
    }
    if (climbs && now - r.seated_us < kEnterLate) return true;

    const uintptr_t other = car::sitting(c, r.seat);
    if (other && other != ped) {
        if (other == ped::local() && now - r.seated_us < kWeSitThere) return true;
        car::take_out(other, beside(c, r.seat));
    }
    if (ped::vehicle(ped)) {
        driveby::sit_back(ped);
        car::take_out(ped, where);
    }
    car::put(ped, c, r.seat);
    done_getting(r, ped, "put there", now);
    return false;
}

}  // namespace

void enters(Rider& r, int vehicle, bool as_passenger, uint64_t now) {
    begins(r.getting, vehicle, as_passenger, now);
    r.leaving = false;
}

void leaves(Rider& r, uint64_t now) {
    stop_driving(r);
    r.vehicle = -1;
    r.getting = {};
    r.leaving = true;
    r.leave_us = now;
    r.started = false;
}

void sits(Rider& r, int vehicle, int seat, uint64_t now) {
    if (r.leaving && now - r.leave_us < kLeaveMax) return;  // it opens the door, the last packets from inside
    r.leaving = false;
    if (r.vehicle == vehicle && r.seat == seat) return;
    stop_driving(r);
    r.vehicle = vehicle;
    r.seat = seat;
    r.seated_us = now;
}

void walks(Rider& r, int action, bool stick, float speed, uint64_t now) {
    stop_driving(r);
    r.vehicle = -1;
    if (!gives_up(r.getting, action, stick, speed, now)) return;
    DLOG("riders: the one for vehicle %d walks away after %d ms", r.getting.vehicle, static_cast<int>((now - r.getting.since) / kMs));
    r.getting = {};
}

void gone(Rider& r) {
    stop_driving(r);
    r = Rider();
}

void update(Rider& r, remote::Player* p, const Vec3& where, uint64_t now) {
    if (!remote::alive(p)) return;
    const uintptr_t ped = remote::ped(p);
    bool busy = false;
    if (r.leaving) {
        busy = work_on_leaving(r, ped, where, now);
    } else if (r.vehicle >= 0) {
        busy = work_on_seat(r, ped, where, now);
    } else if (r.getting.vehicle >= 0) {
        busy = work_on_entering(r, ped, now);
    }
    if (!busy && r.vehicle < 0) {
        // On foot by its packets, whatever the game thinks.
        if (getting_in(ped)) native::Command(0x0792).i(ped::handle_of(ped)).run();  // clear_char_tasks_immediately
        if (ped::vehicle(ped)) car::take_out(ped, where);
    }
    remote::set_busy(p, busy);
}

int free_passenger_seat(uintptr_t vehicle) {
    for (int seat = 1; seat <= car::passenger_seats(vehicle); ++seat) {
        if (!car::sitting(vehicle, seat)) return seat;
    }
    return -1;
}

void enter(uintptr_t ped, uintptr_t vehicle, int seat, int walk_ms) {
    const int32_t who = ped::handle_of(ped), where = car::handle_of(vehicle);
    if (who < 0 || where < 0) return;
    if (ped::weapon(ped) == kParachute) native::Command(0x01B9).i(who).i(0).run();  // set_current_char_weapon, as samp.dll
    if (seat == 0) {
        native::Command(0x05CB).i(who).i(where).i(walk_ms).run();  // task_enter_car_as_driver
    } else {
        // task_enter_car_as_passenger: seats from 0, -1 = the nearest free door
        native::Command(0x05CA).i(who).i(where).i(walk_ms).i(seat > 0 ? seat - 1 : -1).run();
    }
}

void leave(uintptr_t ped, uintptr_t vehicle) {
    const int32_t who = ped::handle_of(ped), where = car::handle_of(vehicle);
    driveby::sit_back(ped);
    if (who >= 0 && where >= 0) native::Command(0x05CD).i(who).i(where).run();  // task_leave_car
}

Vec3 beside(uintptr_t vehicle, int seat) {
    const rot::Basis b = rot::to_basis(car::rotation(vehicle));
    const Vec3 p = car::position(vehicle);
    const float side = seat % 2 == 0 ? -2.2f : 2.2f;  // the driver and every second passenger sit on the left
    return {p.x + b.right.x * side, p.y + b.right.y * side, p.z + 0.5f};
}

}  // namespace sampde::riders
