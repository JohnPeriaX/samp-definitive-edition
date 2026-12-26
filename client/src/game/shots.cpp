#include "game/shots.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "debuglog.h"
#include "game/car.h"
#include "game/driveby.h"
#include "game/gunvoice.h"
#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/ped.h"
#include "game/shotrules.h"
#include "game/vehicles.h"
#include "hooks.h"
#include "log.h"
#include "net/clock.h"
#include "ui/screenshot.h"

namespace sampde::shots {
namespace {

using mem::field;

constexpr size_t kMost = 64;          // of our own that wait for the network
constexpr float kNearUs = 15.0f;      // a line of ours that begins farther from the player is none
constexpr float kFaster = 50.0f;      // samp.dll 0xa0bb0: the sniper's bullet is there at once
constexpr float kSniperReach = 400.0f;  // ... at any frame rate: the rifle's range is 300 m
constexpr int kMinigun = 38;          // one sound that goes on while it fires, not one for every bullet
constexpr int kCamera = 43;           // WEAPON_CAMERA: a photo instead of a shot

bool g_ready = false;
Lag g_lag = Lag::kOff;
std::vector<BulletSync> g_ours;

// The shot the game fires right now: its first line is the bullet, the others are for what went through.
struct Now {
    enum class Whose : uint8_t { kNobody, kOurs, kTheirs } whose = Whose::kNobody;
    bool flown = false;
    int weapon = 0;                      // ours
    uintptr_t by = 0;                    // theirs: the ped
    const BulletSync* shot = nullptr;    // theirs
    uintptr_t target = 0;                // theirs: what it has hit, if that is here
};
Now g_now;

using InstantFn = bool(__fastcall*)(uintptr_t weapon, uintptr_t by, const Vec3* origin, const Vec3* muzzle, uintptr_t target,
                                    const Vec3* at, const Vec3* drive_by, bool, bool effects, bool left_hand);
using SniperFn = bool(__fastcall*)(uintptr_t weapon, uintptr_t by);
using PhotographFn = bool(__fastcall*)(uintptr_t weapon, uintptr_t by, const Vec3* origin);
using LineFn = bool(__fastcall*)(Vec3* start, Vec3* end, Vec3* hit, uintptr_t* what, uint64_t, uint64_t, uint64_t, uint64_t,
                                 uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
using GunSoundFn = void(__fastcall*)(uintptr_t sounds, int32_t weapon, uintptr_t by, int32_t event);
InstantFn o_instant = nullptr;
SniperFn o_sniper = nullptr;
PhotographFn o_photograph = nullptr;
LineFn o_line = nullptr;
GunSoundFn o_gun_sound = nullptr;

Frame frame_of(uintptr_t entity) {
    if (const uintptr_t m = field<uintptr_t>(entity, off::kEntityMatrix))
        return {{field<Vec3>(m, 0x0), field<Vec3>(m, 0x10), field<Vec3>(m, 0x20)}, field<Vec3>(m, 0x30)};
    const float h = field<float>(entity, off::kEntityHeading), s = std::sin(h), c = std::cos(h);
    return {{{c, s, 0}, {-s, c, 0}, {0, 0, 1}}, field<Vec3>(entity, off::kEntityPosition)};
}

// By SA-MP's numbers. Whatever else it is, the ground, an actor or a parked car of the game's: nothing with a number.
Hit hit_of(uintptr_t what, const Vec3& point) {
    Hit hit;
    hit.point = point;
    hit.frame = frame_of(what);
    int id = -1;
    switch (field<uint8_t>(what, off::kEntityStatus) & 7) {
    case off::kEntityIsPed:
        hit.kind = BulletSync::kPlayer;
        id = online::player_of(what);
        break;
    case off::kEntityIsVehicle:
        hit.kind = BulletSync::kVehicle;
        id = vehicles::id_of(what);
        break;
    case off::kEntityIsObject:
        hit.kind = BulletSync::kObject;
        id = objects::id_of(what);
        break;
    default: break;
    }
    if (id < 0) hit.kind = BulletSync::kNothing;
    else hit.id = static_cast<uint16_t>(id);
    return hit;
}

// Where one of our bullets has gone is for the server.
void note(int weapon, Vec3 from, uintptr_t what, const Vec3& point) {
    const uintptr_t me = ped::local();
    const uintptr_t c = ped::vehicle(me);
    // SA-MP tells no shot of a driver, only what it does; an anticheat kicks for one.
    if (!has_bullets(weapon) || (c && car::sitting(c, 0) == me)) return;
    if (weapon == kSniper && !what) return;
    const Vec3 at = ped::position(me);
    if (!(length(less(from, at)) < kNearUs)) from = {at.x, at.y, at.z + 0.7f};
    if (what && !sane(point)) what = 0;
    Hit hit;
    if (what) hit = hit_of(what, point);
    const BulletSync shot = told(weapon, from, what ? &hit : nullptr, g_lag);
    if (g_ours.size() < kMost) g_ours.push_back(shot);
    DLOG("shots: ours with weapon %d %s %d", weapon,
         !what                                ? "into the air"
         : shot.hit == BulletSync::kPlayer  ? "hits player"
         : shot.hit == BulletSync::kVehicle ? "hits vehicle"
         : shot.hit == BulletSync::kObject  ? "hits object"
                                            : "hits no number,",
         shot.hit == BulletSync::kNothing ? -1 : shot.id);
}

bool __fastcall hk_line(Vec3* start, Vec3* end, Vec3* hit, uintptr_t* what, uint64_t a, uint64_t b, uint64_t c, uint64_t d,
                        uint64_t e, uint64_t f, uint64_t g, uint64_t h, uint64_t i, uint64_t j) {
    if (g_now.whose == Now::Whose::kNobody || g_now.flown) return o_line(start, end, hit, what, a, b, c, d, e, f, g, h, i, j);
    g_now.flown = true;
    if (g_now.whose == Now::Whose::kOurs) {
        const bool met = o_line(start, end, hit, what, a, b, c, d, e, f, g, h, i, j);
        note(g_now.weapon, *start, met ? *what : 0, *hit);
        return met;
    }
    // Both ends are variables of the shot, which goes on with them: its tracer, the splash, how far the hit is.
    Line line{*start, *end};
    const Frame target = g_now.target ? frame_of(g_now.target) : Frame{};
    if (aim_line(*g_now.shot, g_now.target ? &target : nullptr, g_lag, ped::position(g_now.by), line)) {
        *start = line.start;
        *end = line.end;
    }
    if (g_now.shot->hit == BulletSync::kPlayer) mem::at<uint8_t>(off::kLineBikers) = 1;
    const bool met = o_line(start, end, hit, what, a, b, c, d, e, f, g, h, i, j);
    // A bullet that has hit nothing here for its owner does not hit us either.
    const uintptr_t me = ped::local();
    if (!*what || g_now.target || !me || (*what != me && *what != ped::vehicle(me))) return met;
    *what = 0;
    *hit = {};
    return false;
}

bool __fastcall hk_instant(uintptr_t weapon, uintptr_t by, const Vec3* origin, const Vec3* muzzle, uintptr_t target,
                           const Vec3* at, const Vec3* drive_by, bool a, bool effects, bool left_hand) {
    // samp.dll (0xa0aa0) says "fired" for every ped but its own and does nothing: the bullet comes with its packet.
    if ((g_lag != Lag::kOff || !g_ready) && remote::plays(by)) return true;
    const bool ours = g_lag != Lag::kOff && g_now.whose == Now::Whose::kNobody && by && by == ped::local();
    if (ours) {
        g_now.whose = Now::Whose::kOurs;
        g_now.weapon = field<int32_t>(weapon, 0);
    }
    const bool fired = o_instant(weapon, by, origin, muzzle, target, at, drive_by, a, effects, left_hand);
    if (ours) g_now = Now();
    return fired;
}

// The bullet FireSniper has just made flies to its end at once, and is told like the others: one shot, one line.
void fly_now(uintptr_t by, int weapon) {
    using WorldLineFn = bool(__fastcall*)(const Vec3*, const Vec3*, Vec3*, uintptr_t*, bool, bool, bool, bool, bool, bool, bool,
                                          bool, uintptr_t);
    const float ticks = mem::at<float>(off::kTimeStep) * 0.5f;
    for (int k = 0; k < off::kBulletCount; ++k) {
        const uintptr_t bullet = mem::g_base + off::kBullets + static_cast<uintptr_t>(k) * off::kBulletSize;
        if (!field<uint8_t>(bullet, off::kBulletFlies) || field<uintptr_t>(bullet, off::kBulletBy) != by) continue;
        Vec3& speed = field<Vec3>(bullet, off::kBulletSpeed);
        const float way = length(speed) * ticks;
        if (!(way > 0)) return;
        float times = std::max(kFaster, kSniperReach / way);
        const Vec3 start = field<Vec3>(bullet, off::kBulletPlace);
        // Beyond the edge of the game's world it would be gone before it has met anything.
        for (const auto& [at, v] : {std::pair{start.x, speed.x}, std::pair{start.y, speed.y}}) {
            const float room = off::kBulletWorld - 1.0f - (v > 0 ? at : -at), step = std::fabs(v) * ticks;
            if (room > 0 && step * times > room) times = room / step;
        }
        speed = {speed.x * times, speed.y * times, speed.z * times};
        const Vec3 end = {start.x + speed.x * ticks, start.y + speed.y * ticks, start.z + speed.z * ticks};
        // As CBulletInfo::Update is about to ask it.
        alignas(16) uint8_t point[off::kColPointSize] = {};
        uintptr_t what = 0;
        uintptr_t& ignored = mem::at<uintptr_t>(off::kIgnoredEntity);
        const uintptr_t before = ignored;
        ignored = by;
        for (uintptr_t rva : {off::kLineDeadPeds, off::kLineBikers, off::kLineTyres}) mem::at<uint8_t>(rva) = 1;
        Vec3& hit = *reinterpret_cast<Vec3*>(point);
        if (!mem::fn<WorldLineFn>(off::kFnProcessLineOfSight)(&start, &end, &hit, &what, true, true, true, true, true, false,
                                                              false, true, 0))
            what = 0;
        for (uintptr_t rva : {off::kLineDeadPeds, off::kLineBikers, off::kLineTyres}) mem::at<uint8_t>(rva) = 0;
        ignored = before;
        note(weapon, start, what, hit);
        mem::fn<void(__fastcall*)()>(off::kFnUpdateBullets)();
        field<uint8_t>(bullet, off::kBulletFlies) = 0;
        return;
    }
}

bool __fastcall hk_sniper(uintptr_t weapon, uintptr_t by) {
    if (remote::plays(by)) return true;
    const int type = field<int32_t>(weapon, 0);
    const bool fired = o_sniper(weapon, by);
    if (fired && g_lag != Lag::kOff && by == ped::local()) fly_now(by, type);
    return fired;
}

// The picture would be taken with our camera.
bool __fastcall hk_photograph(uintptr_t weapon, uintptr_t by, const Vec3* origin) {
    if (remote::plays(by)) return true;
    const bool taken = o_photograph(weapon, by, origin);
    // In this game the arguments are not the ped (the second is the module's base), so the photo is ours when the
    // local player has the camera in hand.
    const uintptr_t me = ped::local();
    const bool ours = me && (by == me || ped::weapon(me) == kCamera);
    DLOG("shots: camera photo weapon %p by %p (ours %d) taken %d", reinterpret_cast<void*>(weapon),
         reinterpret_cast<void*>(by), ours ? 1 : 0, taken ? 1 : 0);
    // Our own camera photo goes to the player's documents as a screenshot, like F8 (SAMP\screens\sa-mp-NNN.png).
    if (taken && ours) screenshot::request(true);
    return taken;
}

// --- another player's ----------------------------------------------------------------------------

double now_ms() { return static_cast<double>(net::now_us()) / 1000.0; }

void sound_of(uintptr_t ped, int weapon) {
    const uintptr_t sounds = ped + off::kPedGunSounds;
    if (field<uint8_t>(sounds, off::kGunSoundsReady)) o_gun_sound(sounds, weapon, ped, off::kEventGunFires);
}

// The gun in somebody's hands. Another player's is silent if the bullet is to be heard, see gunvoice.h.
void __fastcall hk_gun_sound(uintptr_t sounds, int32_t weapon, uintptr_t by, int32_t event) {
    if (event == off::kEventGunFires && g_lag != Lag::kOff && has_bullets(weapon) && weapon != kMinigun) {
        gunvoice::Gun* const gun = remote::gun(by);
        if (gun && gunvoice::by_keys(*gun, weapon, weapon != kSniper, now_ms()) == gunvoice::Own::Silent) return;
    }
    o_gun_sound(sounds, weapon, by, event);
}

Vec3 right_hand(uintptr_t ped, const Vec3* offset) {
    using BoneFn = Vec3*(__fastcall*)(uintptr_t ped, Vec3* out, const Vec3* offset, int32_t bone);
    Vec3 p;
    mem::fn<BoneFn>(off::kFnBonePosition)(ped, &p, offset, off::kBoneRightHand);
    // Without a body the gun fires from here in the game too (0x12e6ba8).
    const Vec3 middle = ped::position(ped);
    return length(less(p, middle)) < 4.0f ? p : Vec3{middle.x, middle.y, middle.z + 0.7f};
}

void fire(uintptr_t ped, void*) {
    const int type = g_now.shot->weapon;
    // A gun for this one shot. The packet names it: the ped may not hold it yet, or not at all in a vehicle.
    alignas(8) uint8_t gun[off::kWeaponSize] = {};
    const uintptr_t weapon = reinterpret_cast<uintptr_t>(gun);
    field<int32_t>(weapon, 0) = type;
    field<int32_t>(weapon, off::kWeaponClip) = field<int32_t>(weapon, off::kWeaponAmmo) = 1;
    const uintptr_t info = mem::g_base + off::kWeaponInfos + static_cast<uintptr_t>(type) * off::kWeaponInfoSize;
    const Vec3 offset = field<Vec3>(info, off::kWeaponInfoMuzzle);
    Vec3 origin = right_hand(ped, nullptr);
    const Vec3 muzzle = right_hand(ped, &offset);
    origin.z += offset.z + 0.15f;
    if (const uintptr_t data = field<uintptr_t>(ped, off::kPedPlayerData)) field<float>(data, off::kPlayerDataFired) = 0;
    o_instant(weapon, ped, &origin, &muzzle, 0, nullptr, nullptr, false, true, false);
    // A minigun on foot or out of a window is heard by the player's keys.
    if (type != kMinigun || (ped::vehicle(ped) && !driveby::leans(ped))) sound_of(ped, type);
}

template <typename Fn>
bool hook(const char* name, uintptr_t rva, const char* signature, Fn detour, Fn& original) {
    return hooks::attach(name, &mem::at<uint8_t>(rva), signature, reinterpret_cast<void*>(detour),
                         reinterpret_cast<void**>(&original));
}

}  // namespace

bool install() {
    // The line first: a shot of ours without it would do damage no bullet accounts for.
    g_ready = hooks::check("CWorld::ProcessLineOfSight", &mem::at<uint8_t>(off::kFnProcessLineOfSight), off::kSigProcessLineOfSight) &&
              hooks::check("CBulletInfo::Update", &mem::at<uint8_t>(off::kFnUpdateBullets), off::kSigUpdateBullets) &&
              hooks::check("CPed::GetBonePosition", &mem::at<uint8_t>(off::kFnBonePosition), off::kSigBonePosition) &&
              hook("CAEWeaponAudioEntity::WeaponFire", off::kFnGunSound, off::kSigGunSound, &hk_gun_sound, o_gun_sound) &&
              hook("CWeapon::ProcessLineOfSight", off::kFnWeaponLine, off::kSigWeaponLine, &hk_line, o_line) &&
              hook("CWeapon::FireInstantHit", off::kFnFireInstantHit, off::kSigFireInstantHit, &hk_instant, o_instant) &&
              hook("CWeapon::FireSniper", off::kFnFireSniper, off::kSigFireSniper, &hk_sniper, o_sniper);
    hook("CWeapon::TakePhotograph", off::kFnTakePhotograph, off::kSigTakePhotograph, &hk_photograph, o_photograph);
    if (!g_ready) SLOG("shots: the game's guns are not as expected, no bullets are told or shown");
    return g_ready;
}

void configure(uint32_t lag_comp) {
    reset();
    if (g_ready) g_lag = lag_of(lag_comp);
    SLOG("shots: the server makes up for lag: %s",
         g_lag == Lag::kOff ? "no" : g_lag == Lag::kFull ? "yes" : "by positions only");
}

void reset() {
    g_lag = Lag::kOff;
    g_ours.clear();
}

void take(std::vector<BulletSync>& out) {
    out.clear();
    out.swap(g_ours);
}

double came(remote::Player* by, const BulletSync& shot, uint64_t received_us) {
    const double now = static_cast<double>(received_us) / 1000.0;
    gunvoice::Gun* const gun = remote::gun(remote::ped(by));
    if (!gun || g_lag == Lag::kOff || !believable(shot)) return now;
    const uintptr_t info = mem::g_base + off::kWeaponInfos + static_cast<uintptr_t>(shot.weapon) * off::kWeaponInfoSize;
    const double cycle = (field<float>(info, off::kWeaponInfoLoopEnd) - field<float>(info, off::kWeaponInfoLoopStart)) * 1000.0;
    gunvoice::by_bullet(*gun, now);
    return gunvoice::due(*gun, shot.weapon, std::clamp(cycle, 10.0, 2000.0), now);
}

void listen(remote::Player* player) {
    gunvoice::Gun* const gun = remote::gun(remote::ped(player));
    if (!gun || !gunvoice::overdue(*gun, now_ms())) return;
    const auto heard = [](uintptr_t ped, void* weapon) { sound_of(ped, *static_cast<const int*>(weapon)); };
    remote::as_shooter(player, heard, &gun->held_type);
}

bool replay(remote::Player* by, const BulletSync& shot, uintptr_t target) {
    if (g_lag == Lag::kOff || g_now.whose != Now::Whose::kNobody || !believable(shot)) return false;
    g_now.whose = Now::Whose::kTheirs;
    g_now.by = remote::ped(by);
    g_now.shot = &shot;
    g_now.target = target;
    const bool fired = remote::as_shooter(by, &fire, nullptr);
    if (!fired && g_now.flown) {  // the game failed in the middle of it: what it had set for its lines goes back
        mem::at<uintptr_t>(off::kIgnoredEntity) = 0;
        for (uintptr_t rva : {off::kLineDeadPeds, off::kLineBikers, off::kLineTyres}) mem::at<uint8_t>(rva) = 0;
    }
    g_now = Now();
    return fired;
}

}  // namespace sampde::shots
