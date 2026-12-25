#include "game/damage.h"

#include "game/actors.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/ped.h"
#include "game/surfing.h"
#include "hooks.h"
#include "log.h"

namespace sampde::damage {
namespace {

using mem::field;

constexpr float kOfAHit = 0.33f;  // what the game lets a hit take off a player; samp.dll sends as much
constexpr int kTorso = 3, kHead = 9;
constexpr int kFall = 54;
constexpr size_t kMost = 64;

std::vector<Report> g_reports;

using DamageFn = void(__fastcall*)(uintptr_t calculator, uintptr_t ped, uintptr_t response, uint8_t speak);
DamageFn o_damage = nullptr;
using VehicleFn = void(__fastcall*)(uintptr_t vehicle, uintptr_t by, int weapon, float amount, const ped::Vec3* place);
VehicleFn o_vehicle = nullptr;
bool g_spares = false;

// What scripts know as the reason of damage. The game has a few numbers more (55 "unidentified", ...).
bool known(int weapon) {
    return (weapon >= 0 && weapon <= 18) || (weapon >= 22 && weapon <= 46) || (weapon >= 49 && weapon <= 54);
}

// ... and for what we do to another player only the weapons themselves, not a fire or a blast of ours.
bool known(Report::Kind kind, int weapon) { return known(weapon) && (kind != Report::Kind::Given || weapon <= 46); }

void tell(Report::Kind kind, int other, uintptr_t calculator) {
    Report r;
    r.kind = kind;
    r.other = other;
    r.amount = field<float>(calculator, off::kDamageAmount) * kOfAHit;
    r.weapon = field<int32_t>(calculator, off::kDamageWeapon);
    r.part = field<int32_t>(calculator, off::kDamagePart);
    if (r.part < kTorso || r.part > kHead) r.part = kTorso;
    if (known(kind, r.weapon) && r.amount >= 0) {
        if (g_reports.size() < kMost) g_reports.push_back(r);
        return;
    }
    static int told = 0;
    if (++told <= 20) SLOG("damage: %.1f by weapon %d is not reported", r.amount, r.weapon);
}

// True: it must not take effect here.
bool judge(uintptr_t calculator, uintptr_t on) {
    const uintptr_t me = ped::local();
    if (!me || !on || !online::in_session()) return false;
    const uintptr_t by = field<uintptr_t>(calculator, off::kDamageBy);
    if (on == me) {
        // What it stands on does not hurt it, nor do the bumps of that: samp.dll 0x9eee1.
        const uintptr_t under = surfing::thing();
        if (under && (by == under || field<int32_t>(calculator, off::kDamageWeapon) == kFall)) return true;
        const int who = online::player_of(by);
        tell(Report::Kind::Taken, who >= 0 ? who : kNobody, calculator);
        return who >= 0 && online::same_team(who);
    }
    const int actor = actors::id_of(on);
    if (by != me) return actor >= 0;  // the others' hits on an actor are for them to report
    if (actor >= 0) {
        tell(Report::Kind::ToActor, actor, calculator);
        return true;  // its health is the server's
    }
    const int whom = online::player_of(on);
    if (whom < 0) return false;
    tell(Report::Kind::Given, whom, calculator);
    return online::same_team(whom);
}

void __fastcall hk_damage(uintptr_t calculator, uintptr_t ped, uintptr_t response, uint8_t speak) {
    const bool worked_out = field<uint8_t>(response, off::kDamageWorkedOut) != 0;  // the game does nothing then
    if (!worked_out && judge(calculator, ped)) return;
    o_damage(calculator, ped, response, speak);
}

void __fastcall hk_vehicle(uintptr_t vehicle, uintptr_t by, int weapon, float amount, const ped::Vec3* place) {
    if (g_spares && by && field<uintptr_t>(vehicle, off::kVehicleDriver) == ped::local() && online::in_session()) {
        const int who = online::player_of(by);
        if (who >= 0 && online::same_team(who)) return;
    }
    o_vehicle(vehicle, by, weapon, amount, place);
}

}  // namespace

void spare_vehicles(bool on) { g_spares = on; }

bool install() {
    hooks::attach("CVehicle::InflictDamage", &mem::at<uint8_t>(off::kFnVehicleHurt), off::kSigVehicleHurt,
                  reinterpret_cast<void*>(&hk_vehicle), reinterpret_cast<void**>(&o_vehicle));
    return hooks::attach("CPedDamageResponseCalculator::ComputeDamageResponse", &mem::at<uint8_t>(off::kFnDamageResponse),
                         off::kSigDamageResponse, reinterpret_cast<void*>(&hk_damage),
                         reinterpret_cast<void**>(&o_damage));
}

void take(std::vector<Report>& out) {
    out.clear();
    out.swap(g_reports);
}

}  // namespace sampde::damage
