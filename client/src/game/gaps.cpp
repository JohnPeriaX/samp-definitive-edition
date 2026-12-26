#include "game/gaps.h"

#include <vector>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "log.h"

namespace sampde::gaps {
namespace {

using mem::field;

struct Gap {
    int32_t model;     // the number SA has for it, which the actor keeps
    const char* mesh;  // the package below /Game/
    const char* name;
};
// All of the 14111 actors of this kind were looked at, nine have no mesh. Of the others four have something new in the
// same place, and for two this game has no mesh at all.
constexpr Gap kGaps[] = {
    {11287, "SanAndreas/Environment/SA/SFSe/", "SM_bigjunct_10b_sfse"},
    {2573, "SanAndreas/Environment/INT/", "SM_hotel_dresser_6"},
};

struct Found {
    ue::Ref actor;
    const Gap* gap;
};
std::vector<Found> g_found;  // to be filled

// Where the class IPLMapActor has its ModelID; 0: not known.
uint32_t model_offset(uintptr_t actor) {
    static uint32_t offset = 0;
    if (!offset) offset = ue::property(actor, "ModelID");
    return offset;
}

uintptr_t empty_component(uintptr_t actor) {
    static uintptr_t mesh_component = 0;
    if (!mesh_component) mesh_component = ue::find_class("StaticMeshComponent");
    const uintptr_t root = field<uintptr_t>(actor, off::kUeRootComponent);
    if (!mesh_component || !root || !ue::is_a(root, mesh_component)) return 0;
    return field<uintptr_t>(root, off::kUeStaticMesh) ? 0 : root;
}

void fill(const Found& f) {
    const uintptr_t component = ue::there(f.actor) ? empty_component(f.actor.object) : 0;
    if (!component) return;
    const std::string name = f.gap->name;
    const uintptr_t mesh = ue::asset("/Game/" + std::string(f.gap->mesh) + name + "." + name);
    struct {
        uintptr_t mesh;
        bool done;
    } p{mesh, false};
    if (mesh) {
        // A component that does not move takes no other mesh once it is in the world, and the game has its own ground
        // to walk on: nothing for Unreal's physics here.
        uint8_t movable = 2, none = 0;
        ue::call(component, "SetMobility", &movable, sizeof(movable));
        ue::call(component, "SetCollisionEnabled", &none, sizeof(none));
        ue::call(component, "SetStaticMesh", &p, sizeof(p));
    }
    SLOG("gaps: the place of model %d %s", f.gap->model, p.done ? "has its mesh again" : "stays empty");
}

}  // namespace

void shown(uintptr_t level) {
    if (!level || !ue::ready()) return;
    static uintptr_t map_actor = 0;
    if (!map_actor) map_actor = ue::find_class("IPLMapActor");
    if (!map_actor) return;
    const auto* actors = field<const uintptr_t*>(level, off::kLevelActors);
    const int32_t count = field<int32_t>(level, off::kLevelActors + 8);
    for (int32_t i = 0; actors && i < count; ++i) {
        const uintptr_t actor = actors[i];
        if (!actor || ue::class_of(actor) != map_actor) continue;
        const uint32_t at = model_offset(actor);
        if (!at) return;
        const int32_t model = field<int32_t>(actor, at);
        for (const Gap& gap : kGaps)
            if (gap.model == model && empty_component(actor)) g_found.push_back({ue::ref_to(actor), &gap});
    }
}

void update() {
    if (g_found.empty()) return;
    const Found f = g_found.back();
    g_found.pop_back();
    fill(f);
}

}  // namespace sampde::gaps
