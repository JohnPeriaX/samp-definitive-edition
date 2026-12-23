#include "game/pillion.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <unordered_map>

#include "debuglog.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "hooks.h"
#include "log.h"

namespace sampde::pillion {
namespace {

using mem::field;

constexpr float kSoftly = 8, kAtOnce = 1000;  // per second, both as the game itself blends these poses
constexpr float kFades = -4;                  // as it ends animations
constexpr int kMostAnimations = 64;

struct Passenger {
    Watch watch;
    int helped = 0;
};
std::unordered_map<uintptr_t, Passenger> g_passengers;  // by ped
bool g_ready = false, g_failed = false;

// The animations people ride this vehicle with, -1: they sit inside.
int group_of(uintptr_t vehicle) {
    using RideFn = const int32_t*(__fastcall*)(uintptr_t vehicle);
    const int32_t* ride = field<RideFn>(field<uintptr_t>(vehicle, 0), off::kVtRideAnimations)(vehicle);
    return ride ? *ride : -1;
}

template <typename Fn>
void each_animation(uintptr_t clump, Fn&& fn) {
    int count = 0;
    for (uintptr_t link = field<uintptr_t>(clump, 0); link && ++count < kMostAnimations; link = field<uintptr_t>(link, 0))
        fn(link - off::kAnimationLink);
}

float as_driver(uintptr_t clump, int group) {  // see Watch::look()
    float most = -1;
    each_animation(clump, [&](uintptr_t a) {
        const int id = field<int16_t>(a, off::kAnimationId);
        if (field<int16_t>(a, off::kAnimationGroup) == group && (id == off::kAnimRide || id == off::kAnimRideStill) &&
            field<float>(a, off::kAnimationBlendDelta) >= 0)
            most = std::max(most, field<float>(a, off::kAnimationBlend));
    });
    return most;
}

// For the log: the ped's tasks, each from the outer to the inner one, and the animations it plays.
std::string doings(uintptr_t ped, uintptr_t clump) {
    using TypeFn = int32_t(__fastcall*)(uintptr_t task);
    using SubFn = uintptr_t(__fastcall*)(uintptr_t task);
    std::string text = "tasks";
    char one[64];
    const uintptr_t mind = field<uintptr_t>(ped, off::kPedIntelligence);
    for (int slot = 0; mind && slot < off::kPrimaryTasks; ++slot) {
        uintptr_t task = field<uintptr_t>(mind, off::kIntelligenceTasks + static_cast<uintptr_t>(slot) * 8);
        for (int depth = 0; task && depth < 8; ++depth) {
            const uintptr_t table = field<uintptr_t>(task, 0);
            const int type = field<TypeFn>(table, off::kVtTaskType)(task);
            std::snprintf(one, sizeof(one), "%s%d", depth ? ">" : " ", type);
            text += one;
            if (type == off::kTaskCarDrive) {
                std::snprintf(one, sizeof(one), "(%#x)", field<uint8_t>(task, off::kCarDriveFlags));
                text += one;
            }
            task = field<SubFn>(table, off::kVtSubTask)(task);
        }
    }
    text += ", animations";
    each_animation(clump, [&](uintptr_t a) {
        std::snprintf(one, sizeof(one), " %d:%d %.2f%+.1f", field<int16_t>(a, off::kAnimationGroup), field<int16_t>(a, off::kAnimationId),
                      field<float>(a, off::kAnimationBlend), field<float>(a, off::kAnimationBlendDelta));
        text += one;
    });
    return text;
}

uintptr_t clump_of(uintptr_t ped) {
    const uintptr_t actor = field<uintptr_t>(ped, off::kEntityRwObject);
    return actor ? field<uintptr_t>(actor, off::kActorClump) : 0;
}

bool fade_left_overs(uintptr_t ped) {
    const uintptr_t clump = clump_of(ped);
    if (!clump) return false;
    int found = 0, ordered = -1;
    each_animation(clump, [&](uintptr_t a) {
        const int group = field<int16_t>(a, off::kAnimationGroup), id = field<int16_t>(a, off::kAnimationId);
        float& delta = field<float>(a, off::kAnimationBlendDelta);
        if (!left_over(group, id, delta, false)) return;
        if (ordered < 0) ordered = ped::task_running(ped, off::kTaskNamedAnimation) ? 1 : 0;
        if (!left_over(group, id, delta, ordered == 1)) return;
        delta = kFades;
        field<uint16_t>(a, off::kAnimationFlags) |= 4;
        ++found;
    });
    if (found) DLOG("pillion: ped %d sits in a vehicle, %d animations over that fade away", ped::handle_of(ped), found);
    return found != 0;
}

void sit(uintptr_t ped, uintptr_t vehicle) {
    const uintptr_t clump = clump_of(ped);
    const uintptr_t actor = field<uintptr_t>(ped, off::kEntityRwObject);
    const int group = clump ? group_of(vehicle) : -1;
    if (group < 0) return;
    Passenger& p = g_passengers[ped];
    const Watch::Do now = p.watch.look(as_driver(clump, group), GetTickCount64());
    if (now == Watch::Do::kNothing) return;
    if (++p.helped <= 2)
        DLOG("pillion: the passenger of a vehicle of model %d still sits like the driver%s: %s", field<int16_t>(vehicle, off::kEntityModel),
             now == Watch::Do::kAtOnce ? " again" : "", doings(ped, clump).c_str());
    using BlendFn = uintptr_t(__fastcall*)(uintptr_t actor, int32_t group, int32_t id, float blend);
    mem::fn<BlendFn>(off::kFnBlendAnimation)(actor, group, off::kAnimRidePassenger, now == Watch::Do::kAtOnce ? kAtOnce : kSoftly);
}

bool sit_safely(uintptr_t ped, uintptr_t vehicle, bool passenger) {
    __try {
        fade_left_overs(ped);
        if (passenger) sit(ped, vehicle);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool fade_safely(uintptr_t ped, bool& found) {
    __try {
        found = fade_left_overs(ped);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

bool left_over(int group, int id, float delta, bool ordered) {
    return group == off::kAnimationOfNoGroup && id == off::kAnimationOfNoGroup && delta >= 0 && !ordered;
}

bool install() {
    g_ready = hooks::check("CAnimManager::BlendAnimation", &mem::at<uint8_t>(off::kFnBlendAnimation), off::kSigBlendAnimation) &&
              hooks::check("CBike::GetRideAnimData", &mem::at<uint8_t>(off::kFnBikeAnimations), off::kSigBikeAnimations);
    if (!g_ready) SLOG("pillion: passengers sit as the game makes them");
    return g_ready;
}

Marks before(uintptr_t ped) {
    const uintptr_t v = ped::vehicle(ped);
    if (!v || field<uintptr_t>(v, off::kVehicleDriver) == ped || field<int32_t>(v, off::kVehicleType) != off::kTypeBike) return {};
    return {v, field<uint16_t>(v, off::kBikeHands)};
}

void after(uintptr_t ped, const Marks& marks) {
    const uintptr_t v = ped::vehicle(ped);
    const bool passenger = v && field<uintptr_t>(v, off::kVehicleDriver) != ped;
    if (!passenger && !g_passengers.empty()) g_passengers.erase(ped);
    if (!v) return;
    if (passenger && marks.bike == v && !field<uint16_t>(v, off::kBikeHands)) field<uint16_t>(v, off::kBikeHands) = marks.hands;
    if (!g_ready || g_failed || sit_safely(ped, v, passenger)) return;
    g_failed = true;
    SLOG("pillion: the game failed on the pose of somebody in a vehicle, they are left alone now");
}

bool calm(uintptr_t ped) {
    bool found = false;
    if (g_ready && !g_failed && !fade_safely(ped, found)) g_failed = true;
    return found;
}

}  // namespace sampde::pillion
