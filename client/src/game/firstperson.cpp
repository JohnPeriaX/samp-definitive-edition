#include "game/firstperson.h"

#include <windows.h>

#include "game/ped.h"
#include "game/ue.h"
#include "log.h"

namespace sampde::firstperson {
namespace {

using mem::field;

constexpr ULONGLONG kLookMs = 1000;  // so often at most who looks is asked for

ue::Ref g_viewer;
ULONGLONG g_asked_at = 0;

// The actor the engine takes the picture for (APlayerController::GetViewTarget): only from it "owner" is counted.
uintptr_t ask_viewer(uintptr_t world) {
    struct {
        uintptr_t world;
        int32_t player;
        uintptr_t controller;
    } who{world, 0, 0};
    static_assert(sizeof(who) == 24);
    const uintptr_t library = ue::default_object("GameplayStatics");
    if (!library || !ue::call(library, "GetPlayerController", &who, sizeof(who)) || !who.controller) return 0;
    uintptr_t target = 0;
    return ue::call(who.controller, "GetViewTarget", &target, sizeof(target)) ? target : 0;
}

void give(uintptr_t actor, uintptr_t owner) {
    if (!actor || actor == owner || field<uintptr_t>(actor, off::kUeOwner) == owner) return;
    // The engine makes the parts already marked anew by itself, and refuses an owner that belongs to the actor.
    ue::call(actor, "SetOwner", &owner, sizeof(owner));
}

void update_inner(uintptr_t me) {
    const uintptr_t actor = field<uintptr_t>(me, off::kEntityRwObject);
    if (!actor) return;
    const ULONGLONG now = GetTickCount64();
    if (now - g_asked_at >= kLookMs) {
        g_asked_at = now;
        const uintptr_t viewer = ask_viewer(actor);
        if (viewer && viewer != g_viewer.object) {
            g_viewer = ue::ref_to(viewer);
            SLOG("first person: the player's body belongs to %s, who looks", ue::name_of(viewer).c_str());
        }
    }
    if (!ue::there(g_viewer)) return;
    give(actor, g_viewer.object);
    for (const uintptr_t at : off::kPedWeaponActors) give(field<uintptr_t>(me, at), g_viewer.object);
}

}  // namespace

void update() {
    static bool failed = false;
    const uintptr_t me = ped::local();
    if (failed || !me) return;
    __try {
        update_inner(me);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        failed = true;
    }
}

}  // namespace sampde::firstperson
