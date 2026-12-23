#include "game/driveby.h"

#include "debuglog.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "hooks.h"
#include "log.h"

namespace sampde::driveby {
namespace {

using mem::field;

constexpr int kBullets = 1;  // how a weapon fires: they hit at once. The task ends with any other
constexpr int16_t kViewOfIt = 55;

bool g_ready = false;

uintptr_t& task_of(uintptr_t ped) {
    return field<uintptr_t>(field<uintptr_t>(ped, off::kPedIntelligence),
                            off::kIntelligenceTasks + off::kScriptedTask * sizeof(uintptr_t));
}

int type_of(uintptr_t task) {
    using TypeFn = int32_t(__fastcall*)(uintptr_t task);
    return field<TypeFn>(field<uintptr_t>(task, 0), off::kVtTaskType)(task);
}

int slot_of(uintptr_t ped) {
    const int slot = field<int8_t>(ped, off::kPedWeaponSlot);
    return slot >= 0 && slot < off::kWeaponSlots ? slot : -1;
}

uintptr_t weapon_in(uintptr_t ped, int slot) {
    return ped + off::kPedWeapons + static_cast<uintptr_t>(slot) * off::kWeaponSize;
}

}  // namespace

bool install() {
    g_ready = hooks::check("CPed::SetCurrentWeapon", &mem::at<uint8_t>(off::kFnSetCurrentWeapon), off::kSigSetCurrentWeapon) &&
              hooks::check("CPed::RemoveWeaponModel", &mem::at<uint8_t>(off::kFnRemoveWeaponModel), off::kSigRemoveWeaponModel) &&
              hooks::check("CTaskSimpleGangDriveBy::ProcessPed", &mem::at<uint8_t>(off::kFnDriveByProcess), off::kSigDriveByProcess);
    if (!g_ready) SLOG("driveby: nobody leans out of a vehicle");
    return g_ready;
}

bool leans(uintptr_t ped) {
    if (!g_ready || !ped || !field<uintptr_t>(ped, off::kPedIntelligence)) return false;
    const uintptr_t task = task_of(ped);
    return task && type_of(task) == off::kTaskDriveBy;
}

bool can(uintptr_t ped) {
    const uintptr_t v = ped::vehicle(ped);
    const uintptr_t handling = v ? field<uintptr_t>(v, off::kVehicleHandling) : 0;
    const int slot = slot_of(ped);
    if (!g_ready || !handling || slot < 0 || field<uintptr_t>(v, off::kVehicleDriver) == ped || !(field<float>(ped, off::kPedHealth) > 0))
        return false;
    const uintptr_t weapon = weapon_in(ped, slot);
    const int type = field<int32_t>(weapon, 0);
    if (type <= 0 || type > off::kLastWeapon || field<int32_t>(weapon, off::kWeaponAmmo) <= 0) return false;
    if (mem::at<int32_t>(off::kWeaponInfos + static_cast<uintptr_t>(type) * off::kWeaponInfoSize) != kBullets) return false;
    return may_lean(field<int32_t>(v, off::kVehicleKind), field<uint8_t>(handling, off::kHandlingAnimations),
                    field<uintptr_t>(v, off::kVehiclePassengers) == ped);
}

bool lean_out(uintptr_t ped) {
    const int32_t handle = ped::handle_of(ped);
    if (handle < 0 || !can(ped)) return false;
    if (leans(ped)) return true;
    // The gun was put away when it got in.
    mem::fn<void(__fastcall*)(uintptr_t, int32_t)>(off::kFnSetCurrentWeapon)(ped, slot_of(ped));
    // task_driveby(ped, at nobody and no vehicle, no place, up to 300 m, every way, to the right, this often)
    native::Command(0x0713).i(handle).i(-1).i(-1).f(0).f(0).f(0).f(300).i(8).i(1).i(20).run();
    DLOG("driveby: ped %d leans out with weapon %d", handle, field<int32_t>(weapon_in(ped, slot_of(ped)), 0));
    return true;
}

void sit_back(uintptr_t ped) {
    if (!leans(ped)) return;
    uintptr_t& slot = task_of(ped);
    const uintptr_t task = slot, table = field<uintptr_t>(task, 0);
    using EndFn = bool(__fastcall*)(uintptr_t task, uintptr_t ped, int32_t how, uintptr_t event);
    field<EndFn>(table, off::kVtMakeAbortable)(task, ped, off::kAbortSoon, 0);
    field<void(__fastcall*)(uintptr_t, uint32_t)>(table, off::kVtDelete)(task, 1);
    slot = 0;
    if (const int hand = slot_of(ped); hand >= 0 && ped::vehicle(ped))
        mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(off::kFnRemoveWeaponModel)(ped, weapon_in(ped, hand));
    if (const uintptr_t data = field<uintptr_t>(ped, off::kPedPlayerData)) field<uint32_t>(data, off::kPlayerDataFlags) &= ~off::kPlayerAimsFreely;
    // The view goes back to the vehicle.
    int16_t& view = mem::at<int16_t>(off::kCameraWeaponMode);
    if (ped == ped::local() && view == kViewOfIt) view = 0;
    DLOG("driveby: ped %d sits back", ped::handle_of(ped));
}

}  // namespace sampde::driveby
