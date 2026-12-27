#include "game/parachute.h"

#include <windows.h>

#include "debuglog.h"
#include "game/materials.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/pool.h"
#include "game/rotation.h"
#include "hooks.h"
#include "log.h"

namespace sampde::parachute {
namespace {

constexpr int kWeapon = 46;
constexpr int kPack = 371, kCanopy = 3131;  // models
constexpr const char* kFile = "PARACHUTE";
constexpr int kOpens = 1039;           // the sound
constexpr float kHeard = 0.1f;         // from here so much of the way to it
constexpr uint64_t kAskAgainMs = 1000;

using AddWeaponModelFn = void(__fastcall*)(uintptr_t ped, int32_t model, bool left);
AddWeaponModelFn o_add_weapon_model = nullptr;

// The hero's body has a socket for the pack (gun_para_Socket on the chest's bone), nobody else's has: there the game
// puts it into the right hand. The chest's bone lies alike in all of them.
void __fastcall hk_add_weapon_model(uintptr_t ped, int32_t model, bool left) {
    o_add_weapon_model(ped, model, left);
    if (model != kPack || left) return;
    constexpr float kHalf = 0.70710678f;
    rot::Worn place;
    place.rotation = {kHalf, 0, kHalf, 0};
    place.location[0] = -9.85f, place.location[1] = 17.83f;
    materials::hang_elsewhere(mem::field<uintptr_t>(ped, off::kEntityRwObject),
                              mem::field<uintptr_t>(ped, off::kPedWeaponActors[0]), "gun_para_Socket", "Spine1", place);
}

uintptr_t object_of(int32_t handle) {
    return pool::from_handle(mem::at<pool::Pool*>(off::kObjectPool), off::kObjectStride, handle);
}

// Our own player's script lets go of these files when it ends: they are asked for again and again.
bool files_are_there(Canopy& c) {
    const uint64_t now = GetTickCount64();
    if (now - c.asked > kAskAgainMs) {
        c.asked = now;
        native::request_model(kCanopy);
        native::request_animations(kFile);
    }
    return native::model_loaded(kCanopy) && native::animations_loaded(kFile);
}

void play(int32_t object, const char* animation, float delta, bool loops) {
    native::Command(0x075A).i(object).s(animation, 23).s(kFile).f(delta).i(loops).i(1).run();  // play_object_anim
}

void make(Canopy& c, int32_t ped, const ped::Vec3& at) {
    native::Command object(0x0107);  // create_object
    object.i(kCanopy).f(at.x).f(at.y).f(at.z).out().run();
    c.object = object.out_int();
    c.open = false;
    if (c.object < 0) return;
    native::Command(0x069B).i(c.object).i(ped).f(0).f(0).f(0).f(0).f(0).f(0).run();  // attach_object_to_char
    native::Command(0x0750).i(c.object).i(0).run();                                  // set_object_visible
    DLOG("parachute: ped %d has a canopy now", ped);
}

void unfold(Canopy& c) {
    c.open = true;
    native::Command(0x08D2).i(c.object).f(0).run();  // set_object_scale
    play(c.object, "PARA_OPEN_O", 1000, false);
    native::Command(0x0750).i(c.object).i(1).run();
    native::Command(0x08D2).i(c.object).f(1).run();
}

void hear_it_open(const ped::Vec3& at) {
    const uintptr_t me = ped::local();
    if (!me) return;
    const ped::Vec3 ears = ped::position(me);
    const auto near_us = [](float ours, float theirs) { return ours + (theirs - ours) * kHeard; };
    native::Command(0x018C).f(near_us(ears.x, at.x)).f(near_us(ears.y, at.y)).f(near_us(ears.z, at.z)).i(kOpens).run();
}

void detach(const Canopy& c) { native::Command(0x0682).i(c.object).f(0).f(0).f(0).i(0).run(); }

}  // namespace

bool install() {
    const bool ok = hooks::attach("CPed::AddWeaponModel", &mem::at<uint8_t>(off::kFnAddWeaponModel), off::kSigAddWeaponModel,
                                  reinterpret_cast<void*>(&hk_add_weapon_model), reinterpret_cast<void**>(&o_add_weapon_model));
    SLOG("parachute: the pack on the backs of others %s", ok ? "ready" : "not available");
    return ok;
}

const Part* part_of(const std::string& animation) {
    static constexpr Part kParts[] = {{"PARA_OPEN", nullptr, false},
                                      {"PARA_FLOAT", "PARA_FLOAT_O", true},
                                      {"PARA_DECEL", "PARA_DECEL_O", true},
                                      {"PARA_STEERL", "PARA_STEERL_O", true},
                                      {"PARA_STEERR", "PARA_STEERR_O", true},
                                      {"PARA_LAND_WATER", "PARA_LAND_WATER_O", false}};
    for (const Part& p : kParts)
        if (animation == p.player) return &p;
    return nullptr;
}

void update(Canopy& c, int32_t handle) {
    const uintptr_t ped = ped::from_handle(handle);
    if (!ped || (c.object < 0 && !c.next)) return;
    if (c.object >= 0 && !object_of(c.object)) c.object = -1;  // the game has cleaned up
    if (ped::weapon(ped) != kWeapon) {  // it has landed
        if (c.object >= 0) {
            detach(c);
            native::Command(0x09A2).i(c.object).run();  // remove_object_elegantly
        }
        c.object = -1;
        return;
    }
    if (!files_are_there(c) || !c.next) return;
    const ped::Vec3 at = ped::position(ped);
    if (c.object < 0) make(c, handle, at);
    const uintptr_t object = object_of(c.object);
    if (!object || !mem::field<uintptr_t>(object, off::kEntityRwObject)) return;
    if (!c.open) unfold(c);
    if (c.next->canopy) play(c.object, c.next->canopy, 1, c.next->loops);
    else hear_it_open(at);
    c.next = nullptr;
}

void take_away(Canopy& c) {
    if (c.object >= 0 && object_of(c.object)) {
        detach(c);
        native::Command(0x0108).i(c.object).run();  // delete_object
    }
    c = {};
}

}  // namespace sampde::parachute
