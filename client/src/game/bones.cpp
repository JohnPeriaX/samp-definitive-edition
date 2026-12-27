#include "game/bones.h"

#include <string>
#include <unordered_map>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "log.h"

namespace sampde::bones {
namespace {

constexpr const char* kHeads[] = {"Jaw", "jaw1", "Head"};
constexpr size_t kForgetAbove = 256;  // actors remembered

struct Head {
    ue::Ref actor, mesh;
    ue::Name bone;
    bool there = false;
};
std::unordered_map<uintptr_t, Head> g_heads;  // by actor

struct BoneIndexCall {  // USkinnedMeshComponent::GetBoneIndex
    ue::Name bone;
    int32_t index = -1;
};
static_assert(sizeof(BoneIndexCall) == 12);

bool has(uintptr_t skeleton, const std::string& name, ue::Name& bone) {
    BoneIndexCall c;
    if (!ue::make_name(name, c.bone) || !ue::call(skeleton, "GetBoneIndex", &c, sizeof(c)) || c.index < 0) return false;
    bone = c.bone;
    return true;
}

struct SocketCall {  // USceneComponent::GetSocketLocation
    ue::Name socket;
    float at[3] = {};
};
static_assert(sizeof(SocketCall) == 20);

Head look_for_head(uintptr_t actor) {
    Head h;
    const uintptr_t mesh = skeleton_of(actor);
    if (!mesh) return h;
    h.actor = ue::ref_to(actor);
    h.mesh = ue::ref_to(mesh);
    for (const char* name : kHeads) {
        if ((h.there = has(mesh, name, h.bone))) break;
    }
    return h;
}

}  // namespace

bool named(uintptr_t skeleton, const std::string& name, ue::Name& bone) {
    if (has(skeleton, name, bone)) return true;
    if (name == "Jaw") return has(skeleton, kHeads[1], bone) || has(skeleton, kHeads[2], bone);
    struct {  // USkinnedMeshComponent::GetParentBone
        ue::Name bone, parent;
    } p;
    if (name != "Spine1" || !has(skeleton, "Neck", p.bone) || !ue::call(skeleton, "GetParentBone", &p, sizeof(p))) return false;
    bone = p.parent;
    return bone.index != 0;
}

uintptr_t skeleton_of(uintptr_t actor) {
    static uintptr_t cls = 0;
    if (!cls) cls = ue::find_class("SkinnedMeshComponent");
    if (!cls) return 0;
    const uintptr_t root = mem::field<uintptr_t>(actor, off::kUeRootComponent);
    if (root && ue::is_a(root, cls)) return root;
    struct {
        uintptr_t cls, out;
    } p{cls, 0};
    if (ue::call(actor, "GetComponentByClass", &p, sizeof(p)) && p.out) return p.out;
    static int told = 0;
    if (told++ < 12) {
        const auto named = [](uintptr_t o) {
            return o ? ue::name_of(o) + " (" + ue::name_of(ue::class_of(o)) + ")" : std::string("none");
        };
        SLOG("bones: no mesh with bones on %s, root %s", named(actor).c_str(), named(root).c_str());
    }
    return 0;
}

bool head(uintptr_t ped, ped::Vec3& out) {
    const uintptr_t actor = ped ? mem::field<uintptr_t>(ped, off::kEntityRwObject) : 0;
    if (!actor || !ue::ready()) return false;
    auto it = g_heads.find(actor);
    // Another actor in the memory of an old one, or its mesh was changed (a new skin).
    if (it == g_heads.end() || !ue::same(it->second.actor, actor) || !ue::there(it->second.mesh)) {
        if (g_heads.size() > kForgetAbove) g_heads.clear();
        const Head h = look_for_head(actor);
        if (!h.mesh.object) return false;  // later: it gets its mesh in a moment
        it = g_heads.insert_or_assign(actor, h).first;
    }
    const Head& h = it->second;
    if (!h.there) return false;
    SocketCall c;
    c.socket = h.bone;
    if (!ue::call(h.mesh.object, "GetSocketLocation", &c, sizeof(c))) return false;
    out = {c.at[0] / 100.0f, -c.at[1] / 100.0f, c.at[2] / 100.0f};
    return true;
}

}  // namespace sampde::bones
