#include "game/acting.h"

#include <windows.h>

#include <algorithm>
#include <cstring>

#include "debuglog.h"
#include "game/driveby.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/poses.h"
#include "game/worn.h"
#include "hooks.h"
#include "log.h"

namespace sampde::acting {
namespace {

namespace msg = net::msg;
using net::animations::How;

constexpr uint64_t kGiveUpMs = 5000;    // an animation file that does not load in this time
constexpr uint64_t kStopAgainMs = 1000;
constexpr uint64_t kActAgainMs = 1000;  // a task the game did not take up is tried again
constexpr int kForever = 100000000;     // ms
constexpr int kAmmo = 9999;             // as samp.dll gives other players

bool g_cj_walk = false;

// --- weapons ------------------------------------------------------------------------------------

bool holdable(int weapon) { return (weapon >= 0 && weapon <= 18) || (weapon >= 22 && weapon <= 46); }

void arm(Act& a, uintptr_t ped, int weapon) {
    if (!holdable(weapon) || ped::weapon(ped) == weapon) return;
    const int model = native::weapon_model(weapon);
    if (model >= 0 && !native::model_loaded(model)) {
        if (a.weapon_asked != model) native::request_model(model);
        a.weapon_asked = model;
        return;
    }
    a.weapon_asked = -1;
    const int slot = mem::at<int32_t>(off::kWeaponInfos + static_cast<uintptr_t>(weapon) * off::kWeaponInfoSize +
                                      off::kWeaponInfoSlot);
    if (slot < 0 || slot >= off::kWeaponSlots) return;
    if (ped::weapon_in_slot(ped, slot).type != weapon || ped::weapon_in_slot(ped, slot).ammo <= 0)
        mem::fn<int32_t(__fastcall*)(uintptr_t, int32_t, int32_t)>(off::kFnGiveWeapon)(ped, weapon, kAmmo);
    mem::fn<void(__fastcall*)(uintptr_t, int32_t)>(off::kFnSetCurrentWeapon)(ped, slot);
    DLOG("acting: ped %d holds weapon %d now%s", ped::handle_of(ped), weapon,
         ped::weapon(ped) == weapon ? "" : ": no, it does not");
}

// --- animations ---------------------------------------------------------------------------------

bool has_file(const std::string& file) { return _stricmp(file.c_str(), "PED") == 0 || native::animations_exist(file.c_str()); }

void want(Act& a, const char* file, const char* name, const How& how) {
    a.next = {file, name, how, GetTickCount64()};
    if (_stricmp(file, "SEX") == 0 || !has_file(a.next.file)) a.next.since = 0;  // samp.dll does not play these either
    else if (_stricmp(file, "PED") != 0 && !native::animations_loaded(file)) native::request_animations(file);
}

void play_what_waits(Act& a, int32_t handle, uint64_t now) {
    if (!a.next.since) return;
    if (_stricmp(a.next.file.c_str(), "PED") != 0 && !native::animations_loaded(a.next.file.c_str())) {
        if (now - a.next.since > kGiveUpMs) a.next.since = 0;
        return;
    }
    a.next.since = 0;
    native::Command(0x0812)  // task_play_anim_non_interruptable
        .i(handle)
        .s(a.next.name.c_str(), 23)
        .s(a.next.file.c_str(), 15)
        .f(a.next.how.delta)
        .i(a.next.how.loop)
        .i(a.next.how.lock_x)
        .i(a.next.how.lock_y)
        .i(a.next.how.freeze)
        .i(a.next.how.time)
        .run();
    DLOG("acting: ped %d plays %s:%s", handle, a.next.file.c_str(), a.next.name.c_str());
}

void follow_animation(Act& a, uintptr_t ped, const net::FootSync& s, uint64_t now) {
    using Do = Animations::Do;
    switch (a.animations.told(s.anim_id, s.anim_flags, ped::task_running(ped, off::kTaskNamedAnimation))) {
    case Do::kPlay: {
        const char* whole = net::animations::name(s.anim_id);
        const char* colon = whole ? std::strchr(whole, ':') : nullptr;
        if (!colon) break;
        const std::string file(whole, colon);
        want(a, file.c_str(), colon + 1, net::animations::unpack(s.anim_flags));
        a.canopy.next = file == "PARACHUTE" ? parachute::part_of(colon + 1) : nullptr;
        break;
    }
    case Do::kEat: {
        How how;
        how.time = -1;
        want(a, "VENDING", "VEND_EAT_P", how);
        break;
    }
    case Do::kStop:
        // A short movement of the arms alone takes its place.
        if (a.next.since || now - a.stopped < kStopAgainMs) break;
        a.stopped = now;
        want(a, "CARRY", "crry_prtial", How());
        break;
    case Do::kNothing: break;
    }
}

// --- special actions ----------------------------------------------------------------------------

void put_down(int32_t handle) { native::Command(0x0792).i(handle).run(); }  // clear_char_tasks_immediately

// One step at a time, as the game needs a moment to end a task.
void follow_action(int player, Act& a, uintptr_t ped, int32_t handle, uint8_t action, uint64_t now) {
    if (now - a.acted < kActAgainMs && (action == kActionJetpack || action == kActionHandsUp)) return;
    if (a.phone != (action == kActionPhone)) {
        a.phone = !a.phone;
        native::Command(0x0729).i(handle).i(a.phone).run();  // task_use_mobile_phone
        return;
    }
    if (a.jetpack && action != kActionJetpack) {
        a.jetpack = false;
        put_down(handle);
        return;
    }
    if (action == kActionJetpack && !ped::task_running(ped, off::kTaskJetpack)) {
        a.jetpack = true;
        a.acted = now;
        native::Command(0x07A7).i(handle).run();  // task_jetpack
        return;
    }
    if (a.hands_up && action != kActionHandsUp) {
        a.hands_up = false;
        put_down(handle);
        return;
    }
    if (action == kActionHandsUp && !ped::task_running(ped, off::kTaskHandsUp)) {
        a.hands_up = true;
        a.acted = now;
        native::Command(0x05C4).i(handle).i(kForever).run();  // task_hands_up
        return;
    }
    if (a.piss != (action == kActionPiss)) {
        a.piss = !a.piss;
        if (a.piss) {
            How how;
            how.loop = true;
            how.time = -1;
            want(a, "PAULNMAC", "Piss_loop", how);
            a.stream = start_stream(handle);
        } else {
            stop_stream(a.stream);
            put_down(handle);
        }
        return;
    }
    const uint8_t thing = thing_of(action) ? action : 0;
    if (a.thing != thing) {
        a.thing = thing;
        worn::hold(player, thing_of(thing));
    }
}

void start_anew(int player, Act& a, int32_t handle) {
    if (a.thing) worn::hold(player, nullptr);
    if (a.stream >= 0) stop_stream(a.stream);
    parachute::take_away(a.canopy);
    a = Act();
    a.ped = handle;
}

void step(int player, Act& a, remote::Player* p, const net::FootSync& s, uint64_t time_us) {
    const uintptr_t ped = remote::ped(p);
    const int32_t handle = ped::handle_of(ped);
    if (handle < 0) return;
    if (handle != a.ped) start_anew(player, a, handle);
    const uint64_t now = GetTickCount64();
    const uint8_t action = s.special_action;
    remote::set_pose(p, action == kActionCuffed ? poses::Pose::cuffed
                                                : action == kActionCarrying ? poses::Pose::carrying : poses::Pose::none);
    if (action == kActionGettingIn || action == kActionGettingOut || ped::in_vehicle(ped)) return;
    if (a.packet != time_us) {
        a.packet = time_us;
        arm(a, ped, thing_of(action) ? 0 : s.weapon);
        follow_animation(a, ped, s, now);
    }
    follow_action(player, a, ped, handle, action, now);
    play_what_waits(a, handle, now);
    parachute::update(a.canopy, handle);
}

bool arm_safely(Act& a, uintptr_t ped, int weapon) {
    __try {
        arm(a, ped, weapon);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// False: the game's code failed (an access violation, caught here so the game goes on).
bool step_safely(int player, Act& a, remote::Player* p, const net::FootSync& s, uint64_t time_us) {
    __try {
        step(player, a, p, s, time_us);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// --- in a vehicle ---------------------------------------------------------------------------------

// Who leans out of the window does it with the gun of the packets in the hand (samp.dll 0x13300).
void lean(Act& a, uintptr_t ped, const net::PassengerSync* seat) {
    if (!seat) {
        driveby::sit_back(ped);
        return;
    }
    arm(a, ped, seat->weapon);
    const uint64_t now = GetTickCount64();
    if (driveby::leans(ped) || ped::weapon(ped) != seat->weapon || now - a.leaned < kActAgainMs) return;
    a.leaned = now;
    driveby::lean_out(ped);
}

bool lean_safely(Act& a, uintptr_t ped, const net::PassengerSync* seat) {
    __try {
        lean(a, ped, seat);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// --- our own animation ----------------------------------------------------------------------------

// The last animation the game started on our ped by itself.
struct Started {
    int group = 0, id = 0;
    float blend = 0;
    bool any = false;
} g_started;

void note(uintptr_t actor, int group, int id, float blend) {
    constexpr int kNotTold = 0xA0;  // samp.dll leaves this one of the first group out
    const uintptr_t me = ped::local();
    if (!me || actor != mem::field<uintptr_t>(me, off::kEntityRwObject) || (group == 0 && id == kNotTold)) return;
    g_started = {group, id, blend, true};
}

using AddFn = uintptr_t(__fastcall*)(uintptr_t actor, int32_t group, int32_t id);
using BlendFn = uintptr_t(__fastcall*)(uintptr_t actor, int32_t group, int32_t id, float blend);
AddFn o_add = nullptr;
BlendFn o_blend = nullptr;

// The blend is that of the last one that was blended in, whatever was added since (samp.dll 0x9f4e0 and 0x9f550): running
// after a sprint is told with the 2 of the sprint.
uintptr_t __fastcall hk_add(uintptr_t actor, int32_t group, int32_t id) {
    note(actor, group, id, g_started.blend);
    return o_add(actor, group, id);
}

uintptr_t __fastcall hk_blend(uintptr_t actor, int32_t group, int32_t id, float blend) {
    note(actor, group, id, blend);
    return o_blend(actor, group, id, blend);
}

// The key of the animation behind a group and a number: the first field of its hierarchy.
uint32_t key_of(int group, int id) {
    const uintptr_t groups = mem::at<uintptr_t>(off::kAnimationGroups);
    if (!groups || group < 0) return 0;
    const uintptr_t g = groups + static_cast<uintptr_t>(group) * off::kAnimationGroupSize;
    const uintptr_t list = mem::field<uintptr_t>(g, off::kGroupAnimations);
    const int at = id - mem::field<int32_t>(g, off::kGroupFirst);
    if (!list || at < 0 || at >= mem::field<int32_t>(g, off::kGroupCount)) return 0;
    const uintptr_t hierarchy = mem::field<uintptr_t>(list + static_cast<uintptr_t>(at) * off::kGroupAnimationSize,
                                                      off::kGroupAnimationHierarchy);
    return hierarchy ? mem::field<uint32_t>(hierarchy, 0) : 0;
}

void look_at_own(uintptr_t me, uint16_t& id, uint16_t& flags) {
    id = flags = 0;
    int number = 0;
    if (const uintptr_t task = ped::find_task(me, off::kTaskNamedAnimation)) {
        char name[25] = {}, file[17] = {};
        memcpy(name, &mem::field<char>(task, off::kNamedAnimationName), 24);
        memcpy(file, &mem::field<char>(task, off::kNamedAnimationFile), 16);
        number = net::animations::find(file, name);
        How how;
        how.delta = mem::field<float>(task, off::kNamedAnimationDelta);
        const uint32_t as = mem::field<uint32_t>(task, off::kNamedAnimationFlags);
        how.loop = (as & 0x2) != 0;
        how.lock_x = (as & 0x40) != 0;
        how.lock_y = (as & 0x80) != 0;
        how.freeze = !(as & 0x8);
        how.time = mem::field<int32_t>(task, off::kNamedAnimationTime);
        flags = net::animations::pack(how);
    } else if (g_started.any) {
        number = net::animations::find(key_of(g_started.group, g_started.id));
        flags = net::animations::pack_own(g_started.blend);
        const bool as_cj = g_cj_walk || mem::field<int16_t>(me, off::kEntityModel) == 0;
        if (looks_like_cheating(number, as_cj)) {
            static int told = 0;
            if (told < 5 && ++told) SLOG("acting: our animation %d (group %d) is not told", number, g_started.group);
            number = 0;
        }
    }
    id = static_cast<uint16_t>(number);
    if (!number) flags = 0;
    static int last = -1;
    if (number != last) {
        last = number;
        const char* what = net::animations::name(number);
        DLOG("acting: our animation is %d %s, flags %#x (group %d, id %d)", number, what ? what : "-", flags,
             g_started.group, g_started.id);
    }
}

}  // namespace

bool install() {
    bool ok = hooks::attach("CAnimManager::AddAnimation", &mem::at<uint8_t>(off::kFnAddAnimation), off::kSigAddAnimation,
                            reinterpret_cast<void*>(&hk_add), reinterpret_cast<void**>(&o_add));
    ok &= hooks::attach("CAnimManager::BlendAnimation", &mem::at<uint8_t>(off::kFnBlendAnimation),
                        off::kSigBlendAnimation, reinterpret_cast<void*>(&hk_blend), reinterpret_cast<void**>(&o_blend));
    ok &= hooks::check("CPed::GiveWeapon", &mem::at<uint8_t>(off::kFnGiveWeapon), off::kSigGiveWeapon);
    ok &= hooks::check("CPed::SetCurrentWeapon", &mem::at<uint8_t>(off::kFnSetCurrentWeapon), off::kSigSetCurrentWeapon);
    SLOG("acting: weapons and animations of the players %s", ok ? "ready" : "not available");
    return ok;
}

void configure(bool cj_walk) { g_cj_walk = cj_walk; }

void order(Act& a, const msg::ActorAnimation& m) {
    How how;
    how.delta = m.delta;
    how.loop = m.loop != 0;
    how.lock_x = m.lock_x != 0;
    how.lock_y = m.lock_y != 0;
    how.freeze = m.freeze != 0;
    how.time = static_cast<int>(m.time);
    a.animations.ordered();
    want(a, m.file.c_str(), m.name.c_str(), how);
    a.next.ordered = true;
}

void stop(Act& a, remote::Player* p) {
    a.next.since = 0;
    const uintptr_t ped = p ? remote::ped(p) : 0;
    if (ped && (!ped::vehicle(ped) || ped::task_running(ped, off::kTaskNamedAnimation)))
        native::Command(0x0687).i(ped::handle_of(ped)).run();  // clear_char_tasks
}

void on_foot(int player, Act& a, remote::Player* p, const net::FootSync& s, uint64_t time_us) {
    if (!remote::alive(p) || remote::dead(p) || remote::broken(p) || a.failed) return;
    if (step_safely(player, a, p, s, time_us)) return;
    a.failed = true;  // it only walks from now on
    SLOG("acting: the game failed on player %d: weapon %d, animation %d, action %d", player, s.weapon, s.anim_id,
         s.special_action);
}

// Between two guns the packets of a player on foot name none for a moment, and the first bullet often comes before the
// next of them. samp.dll 0.3.7-R3 (0x15df0) takes the gun from the bullet.
void fires(Act& a, remote::Player* p, int weapon) {
    if (!remote::alive(p) || remote::dead(p) || remote::broken(p) || remote::busy(p) || a.failed || a.thing) return;
    const uintptr_t ped = remote::ped(p);
    if (!ped::in_vehicle(ped) && !arm_safely(a, ped, weapon)) a.failed = true;
}

void in_vehicle(int player, Act& a, remote::Player* p, const net::PassengerSync* seat) {
    if (!remote::alive(p) || remote::dead(p) || remote::broken(p)) return;
    remote::set_pose(p, seat && seat->cuffed ? poses::Pose::cuffed : poses::Pose::none);
    const uintptr_t ped = remote::ped(p);
    const bool out = seat && seat->drive_by && ped::in_vehicle(ped) && !remote::busy(p);
    if (!a.failed && !lean_safely(a, ped, out ? seat : nullptr)) {
        a.failed = true;
        SLOG("acting: the game failed on player %d, who leans out of a vehicle", player);
    }
    if (a.thing) {
        a.thing = 0;
        worn::hold(player, nullptr);
    }
    if (a.stream >= 0) stop_stream(a.stream);
    parachute::take_away(a.canopy);
    a.piss = a.jetpack = a.hands_up = false;  // sitting down has ended them
    if (!a.next.since) return;
    if (a.next.ordered && _stricmp(a.next.name.c_str(), "CAR_SIT") == 0) stop(a, p);  // see orders::animate()
    if (a.next.ordered) play_what_waits(a, ped::handle_of(ped), GetTickCount64());
    else a.next.since = 0;
}

void gone(int player, Act& a) {
    start_anew(player, a, -1);  // the effect hangs on the ped
}

int32_t start_stream(int32_t ped) {
    // create_fx_system_on_char_with_direction, play_fx_system
    native::Command make(0x066A);
    make.s("PETROLCAN").i(ped).f(0).f(0.58f).f(-0.08f).f(0).f(0.01f).f(0).i(1).out().run();
    const int32_t fx = make.out_int();
    if (fx > 0) native::Command(0x064C).i(fx).run();
    return fx > 0 ? fx : -1;
}

void stop_stream(int32_t& stream) {
    if (stream >= 0) native::Command(0x0650).i(stream).run();  // kill_fx_system
    stream = -1;
}

void own_animation(uintptr_t me, uint16_t& id, uint16_t& flags) {
    __try {
        look_at_own(me, id, flags);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        id = flags = 0;
    }
}

}  // namespace sampde::acting
