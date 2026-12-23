#include "game/riders.h"

#include "game/car.h"
#include "game/driveby.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/vehicles.h"
#include "log.h"

namespace sampde::riders {
namespace {

using ped::Vec3;

constexpr uint64_t kMs = 1000;
constexpr uint64_t kTaskStarts = 300 * kMs;    // the game needs a few frames to begin
constexpr uint64_t kEnterMax = 8000 * kMs;     // walking to the door included
constexpr uint64_t kEnterLate = 1200 * kMs;    // how long our copy may still climb in when its owner sits
constexpr uint64_t kLeaveMax = 2500 * kMs;
constexpr uint64_t kStickCancels = 600 * kMs;  // its owner walks away instead of getting in
constexpr uint64_t kWeSitThere = 1500 * kMs;   // the local player keeps the seat so long
constexpr int32_t kWalkTimeMs = 3000;           // then the game puts the ped into the seat (samp.dll 0xa6cd0)

bool getting_in(uintptr_t ped) {
    return ped::task_vehicle(ped, off::kTaskEnterAsDriver) || ped::task_vehicle(ped, off::kTaskEnterAsPassenger);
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
    if (t < kLeaveMax && (getting_out(ped) || (in && t < kTaskStarts))) return true;
    if (in) car::take_out(ped, where);
    r.leaving = false;
    return false;
}

bool work_on_entering(Rider& r, uintptr_t ped, uint64_t now) {
    const uintptr_t c = vehicles::find(r.entering);
    const uint64_t t = now - r.enter_us;
    if (c && t < kEnterMax) {
        if (!r.started) {
            enter(ped, c, r.as_passenger ? kNearestSeat : 0);
            r.started = true;
            return true;
        }
        // Already inside: the first packet from there is on its way.
        if (getting_in(ped) || t < kTaskStarts || ped::vehicle(ped) == c) return true;
    }
    r.entering = -1;
    return false;
}

bool work_on_seat(Rider& r, uintptr_t ped, const Vec3& where, uint64_t now) {
    const uintptr_t c = vehicles::find(r.vehicle);
    if (!c) return true;  // it is still loading
    const bool climbs = getting_in(ped);
    if (!climbs && car::seat_of(c, ped) == r.seat) {
        r.entering = -1;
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
    r.entering = -1;
    return false;
}

}  // namespace

void enters(Rider& r, int vehicle, bool as_passenger, uint64_t now) {
    r.entering = vehicle;
    r.as_passenger = as_passenger;
    r.enter_us = now;
    r.leaving = false;
    r.started = false;
}

void leaves(Rider& r, uint64_t now) {
    stop_driving(r);
    r.vehicle = -1;
    r.entering = -1;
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

void walks(Rider& r, bool holds_stick, uint64_t now) {
    stop_driving(r);
    r.vehicle = -1;
    if (r.entering >= 0 && holds_stick && now - r.enter_us > kStickCancels) r.entering = -1;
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
    } else if (r.entering >= 0) {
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

void enter(uintptr_t ped, uintptr_t vehicle, int seat) {
    const int32_t who = ped::handle_of(ped), where = car::handle_of(vehicle);
    if (who < 0 || where < 0) return;
    if (seat == 0) {
        native::Command(0x05CB).i(who).i(where).i(kWalkTimeMs).run();  // task_enter_car_as_driver
    } else {
        // task_enter_car_as_passenger: seats from 0, -1 = the nearest free door
        native::Command(0x05CA).i(who).i(where).i(kWalkTimeMs).i(seat > 0 ? seat - 1 : -1).run();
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
