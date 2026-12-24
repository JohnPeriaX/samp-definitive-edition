#include "game/seats.h"

#include "game/car.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::seats {
namespace {

// CPed::SetPedPositionInCar: every frame of whoever sits in a vehicle.
using Sit = void(__fastcall*)(uintptr_t ped);
Sit o_sit = nullptr;

struct {
    uintptr_t vehicle = 0;
    Place at;  // of the local player, as the game has it
} g_ours;

void __fastcall hk_sit(uintptr_t ped) {
    o_sit(ped);
    const uintptr_t vehicle = ped::vehicle(ped);
    const bool ours = ped == ped::local();
    if (ours) g_ours.vehicle = 0;
    if (!vehicle) return;
    const Place* seat = of(car::model(vehicle), car::seat_of(vehicle, ped));
    if (!seat) return;
    if (ours) g_ours = {vehicle, car::offset(vehicle, ped::position(ped))};
    ped::set_position(ped, car::point(vehicle, *seat));
}

}  // namespace

int guess(uintptr_t vehicle, const Place& at) {
    const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(car::model(vehicle)) * 8);
    const uintptr_t parts = info ? mem::field<uintptr_t>(info, off::kModelVehicleParts) : 0;
    if (!parts) return -1;
    const car::Kind k = car::kind(vehicle);
    return guess(at, mem::field<Place>(parts, off::kPartsFrontSeat), mem::field<Place>(parts, off::kPartsRearSeat),
                 car::passenger_seats(vehicle), k == car::Kind::Bike || k == car::Kind::Bmx || k == car::Kind::Quad);
}

bool install() {
    return hooks::attach("CPed::SetPedPositionInCar", &mem::at<uint8_t>(off::kFnSitInCar), off::kSigSitInCar,
                         reinterpret_cast<void*>(&hk_sit), reinterpret_cast<void**>(&o_sit));
}

Place told(uintptr_t ped) {
    const uintptr_t vehicle = ped::vehicle(ped);
    if (!vehicle || ped != ped::local() || g_ours.vehicle != vehicle) return ped::position(ped);
    return car::point(vehicle, g_ours.at);
}

}  // namespace sampde::seats
