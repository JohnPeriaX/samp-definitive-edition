#include "game/mapactors.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "game/gamefiles.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/pool.h"
#include "game/ue.h"
#include "log.h"

namespace sampde::mapactors {
namespace {

constexpr float kCell = 32.0f;   // the grid of the small removals; bigger ones are tried against every actor
constexpr float kSlack = 0.05f;  // the actors stand where the original map has its entities, give or take this
// ... but not all: the DE moved the pivots of some models up or down (bevtree1 0.9 m down, vgs_palm03 0.56 m up), not
// sideways. An actor of the removal's model within this, straight up or down, is it.
constexpr float kRepivotFlat = 0.05f, kRepivotUp = 3.0f;
// A big piece of the map (a square, a block) may have its pivot far from SA's: an actor of the model this wide at
// least whose bounds hold the removal's point is it (pershingsq2_lan: nothing within 3 m of SA's point).
constexpr float kBigHalf = 8.0f, kBigReach = 64.0f, kBigUp = 10.0f;

// kPiece: a static mesh component, judged by its own mesh and place. Some of this game's map is not an actor per
// entity: a piece of a bigger one (Pershing Square's pershingsq2_lan: no actor of its name within 80 m).
// kCopies: an instanced static mesh component, one mesh drawn at many places: its copies a removal covers are hidden
// one by one.
enum Kind : uint8_t { kFree, kOther, kActor, kPiece, kCopies };

// What a slot of Unreal's object array held at the last look.
struct Seen {
    uintptr_t object = 0;
    uintptr_t cls = 0;
    float at[3] = {};
    uint32_t epoch = 0;    // of the removals it was judged against; 0: to judge
    int32_t removal = -1;  // the removal that covers it: hidden by us
    Kind kind = kFree;
    uint32_t mesh = 0;        // a piece's: the hash of its mesh's name (without SM_), 0 none (yet)
    uint8_t collision = 0xFF;  // a hidden piece's own collision before, 0xFF: not taken away
};

std::vector<Removal> g_removals;
std::vector<uint32_t> g_name_hashes;  // per removal: of its model's name, 0 any
std::unordered_set<uint32_t> g_names;  // the hashes of the removals' model names
std::vector<int> g_hits;  // per removal: actors it covers
std::unordered_map<uint64_t, std::vector<int>> g_grid;
std::vector<int> g_big;
uint32_t g_epoch = 1;
std::vector<Seen> g_seen;
uintptr_t g_actor_class = 0, g_mesh_component_class = 0, g_instanced_class = 0;
std::unordered_map<uintptr_t, bool> g_is_actor;      // by class
std::unordered_map<uintptr_t, uint8_t> g_mesh_kind;  // by class: 0 other, 1 a static mesh component, 2 an instanced one
bool g_broken = false;

struct alignas(16) Xform {  // FTransform
    float rotation[4];
    float translation[4];
    float scale[4];
};
static_assert(sizeof(Xform) == 48);
// An instanced component's copies are found by place, not kept by index: the game may add and take away copies (the
// indices move) or show one again. So every so many scans the copies a removal covers are looked for again.
struct Copies {
    size_t judged = 0;  // removals looked at
    std::vector<std::pair<int32_t, int32_t>> removals;  // of its mesh's model: the removal, its copies hidden here
};
std::unordered_map<int32_t, Copies> g_copies;  // by the component's slot in the object array
bool g_copies_broken = false;  // its functions are not as known: copies are left
uint32_t g_scans = 0;
constexpr uint32_t kCopiesLookEvery = 10;  // scans

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string without_prefix(std::string s) {
    for (const char* p : {"bp_col_", "bp_", "sm_", "dyn_"}) {
        if (s.rfind(p, 0) == 0) {
            s.erase(0, std::strlen(p));
            break;
        }
    }
    return s;
}

// The names an actor may give its model by: its class (BP_<model>_C), itself (SM_<model>, Dyn_<model>), the mesh
// of its root (SM_<model>). The first is the class's own name, lower case, without its _C.
void names_of(uintptr_t actor, std::vector<std::string>& out) {
    out.clear();
    std::string cls = lower(ue::name_of(ue::class_of(actor)));
    if (cls.size() > 2 && cls.compare(cls.size() - 2, 2, "_c") == 0) cls.resize(cls.size() - 2);
    out.push_back(cls);
    out.push_back(without_prefix(cls));
    out.push_back(without_prefix(lower(ue::name_of(actor))));
    const uintptr_t root = mem::field<uintptr_t>(actor, off::kUeRootComponent);
    if (root && g_mesh_component_class && ue::is_a(root, g_mesh_component_class)) {
        if (const uintptr_t mesh = mem::field<uintptr_t>(root, off::kUeStaticMesh))
            out.push_back(without_prefix(lower(ue::name_of(mesh))));
    }
}

// For a removal of any model: the actors this game makes of its map, not those of vehicles, peds and the like.
bool part_of_map(const std::string& cls) {
    if (cls == "iplmapactor" || cls == "gtasmactor" || cls == "gtaroadsign") return true;
    if (cls.rfind("bp_", 0) != 0) return false;
    for (const char* not_map : {"pickup", "vehicle", "veh_", "ped", "player", "weapon", "projectile", "camera",
                                "upgradepart", "spawnedbreakable"})
        if (cls.compare(3, std::strlen(not_map), not_map) == 0) return false;
    return true;
}

uint32_t hash_of(const std::string& text) {  // FNV-1a, never 0
    uint32_t h = 2166136261u;
    for (const char c : text) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    return h ? h : 1;
}

// 1: a static mesh component, 2: an instanced one (one component draws many copies: hiding it would hide them all).
uint8_t mesh_kind_of(uintptr_t cls) {
    const auto it = g_mesh_kind.find(cls);
    if (it != g_mesh_kind.end()) return it->second;
    bool mesh = false, instanced = false;
    for (uintptr_t c = cls; c; c = mem::field<uintptr_t>(c, off::kUeSuper)) {
        mesh = mesh || c == g_mesh_component_class;
        instanced = instanced || (g_instanced_class && c == g_instanced_class);
    }
    const uint8_t kind = !mesh ? 0 : instanced ? 2 : 1;
    g_mesh_kind.emplace(cls, kind);
    return kind;
}

bool is_actor_class(uintptr_t cls) {
    const auto it = g_is_actor.find(cls);
    if (it != g_is_actor.end()) return it->second;
    bool yes = false;
    for (uintptr_t c = cls; c && !yes; c = mem::field<uintptr_t>(c, off::kUeSuper)) yes = c == g_actor_class;
    g_is_actor.emplace(cls, yes);
    return yes;
}

// The actors that draw what scripts and the game made (the server's objects, vehicles, peds) stay: an object of
// the map has kEntityFromMap.
void collect_protected(std::unordered_set<uintptr_t>& out) {
    struct Of {
        uintptr_t global, stride;
        bool objects;
    };
    const Of pools[] = {{off::kObjectPool, off::kObjectStride, true},
                        {off::kVehiclePool, off::kVehicleSize, false},
                        {off::kPedPool, off::kPedSize, false}};
    for (const Of& of : pools) {
        const pool::Pool* p = mem::at<pool::Pool*>(of.global);
        if (!p || !p->objects || !p->flags) continue;
        for (int32_t i = 0; i < p->size; ++i) {
            if (p->flags[i] & 0x80) continue;
            const uintptr_t e = reinterpret_cast<uintptr_t>(p->objects) + static_cast<uintptr_t>(i) * of.stride;
            const uintptr_t picture = mem::field<uintptr_t>(e, off::kEntityRwObject);
            if (!picture) continue;
            if (of.objects && (mem::field<uint32_t>(e, off::kEntityFlags2) & off::kEntityFromMap)) continue;
            out.insert(picture);
        }
    }
}

int64_t cell(float v) { return static_cast<int64_t>(std::floor(v / kCell)); }
uint64_t key(int64_t x, int64_t y) { return (static_cast<uint64_t>(x) << 32) ^ static_cast<uint32_t>(y); }

float distance(const float p[3], const ped::Vec3& q) {
    const float dx = p[0] - q.x, dy = p[1] - q.y, dz = p[2] - q.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Hidden in the game and without collision: all of its components, its child actors too. Undone the same way.
void set_hidden(uintptr_t actor, bool hidden) {
    bool collision = !hidden;
    ue::call(actor, "SetActorHiddenInGame", &hidden, 1);
    ue::call(actor, "SetActorEnableCollision", &collision, 1);
}

// The actor's bounds in SA's metres (AActor::GetActorBounds): centre and half sizes.
bool bounds_of(uintptr_t actor, float centre[3], float half[3]) {
    const uint16_t size = ue::params_size(actor, "GetActorBounds");
    if (size != 28 && size != 32) return false;  // bOnlyCollidingComponents, Origin, BoxExtent(, bIncludeFromChildActors)
    alignas(4) uint8_t params[32] = {};
    if (!ue::call(actor, "GetActorBounds", params, size)) return false;
    const float* origin = reinterpret_cast<const float*>(params + 4);
    const float* extent = reinterpret_cast<const float*>(params + 16);
    centre[0] = origin[0] / 100.0f;
    centre[1] = -origin[1] / 100.0f;
    centre[2] = origin[2] / 100.0f;
    for (int k = 0; k < 3; ++k) half[k] = std::fabs(extent[k]) / 100.0f;
    return half[0] > 0 || half[1] > 0 || half[2] > 0;
}

// How far a point is outside the bounds, sideways and up or down: 0 inside.
void outside(const ped::Vec3& q, const float c[3], const float h[3], float* flat, float* up) {
    const float dx = std::max(0.0f, std::fabs(q.x - c[0]) - h[0]);
    const float dy = std::max(0.0f, std::fabs(q.y - c[1]) - h[1]);
    *flat = std::sqrt(dx * dx + dy * dy);
    *up = std::max(0.0f, std::fabs(q.z - c[2]) - h[2]);
}

// A piece hidden in the game (USceneComponent::SetHiddenInGame) and without its own collision, or back as it was.
void set_piece_hidden(Seen& s, uintptr_t piece, bool hidden) {
    static uint16_t size = 0;
    if (!size) size = ue::params_size(piece, "SetHiddenInGame");
    if (size != 2) return;  // NewHidden, bPropagateToChildren
    uint8_t params[2] = {static_cast<uint8_t>(hidden), 0};
    ue::call(piece, "SetHiddenInGame", params, size);
    if (hidden && s.collision == 0xFF) {
        uint8_t was = 0xFF;
        if (ue::call(piece, "GetCollisionEnabled", &was, 1) && was != 0xFF) {
            uint8_t none = 0;  // ECollisionEnabled::NoCollision
            if (ue::call(piece, "SetCollisionEnabled", &none, 1)) s.collision = was;
        }
    } else if (!hidden && s.collision != 0xFF) {
        uint8_t was = s.collision;
        ue::call(piece, "SetCollisionEnabled", &was, 1);
        s.collision = 0xFF;
    }
}

// The removal that covers a piece with that mesh at p, -1 = none: its place, or straight above or below it.
int covering_piece(uint32_t mesh, const float p[3]) {
    const int64_t cx = cell(p[0]), cy = cell(p[1]);
    for (int64_t x = cx - 1; x <= cx + 1; ++x)
        for (int64_t y = cy - 1; y <= cy + 1; ++y) {
            const auto it = g_grid.find(key(x, y));
            if (it == g_grid.end()) continue;
            for (const int i : it->second) {
                if (g_name_hashes[i] != mesh) continue;
                const Removal& r = g_removals[i];
                const float dx = p[0] - r.at.x, dy = p[1] - r.at.y, dz = p[2] - r.at.z;
                const float flat = std::sqrt(dx * dx + dy * dy);
                if (std::sqrt(flat * flat + dz * dz) <= r.radius + kSlack ||
                    (flat <= r.radius + kRepivotFlat && std::fabs(dz) <= r.radius + kRepivotUp))
                    return i;
            }
        }
    for (const int i : g_big) {
        if (g_name_hashes[i] != mesh) continue;
        const Removal& r = g_removals[i];
        if (distance(p, r.at) <= r.radius + kSlack) return i;
    }
    return -1;
}

// The removal that covers the actor at p, -1 = none.
int covering(uintptr_t actor, const float p[3]) {
    static std::vector<int> nearby;
    static std::vector<std::string> names;
    nearby.assign(g_big.begin(), g_big.end());
    // Two cells around: a big piece's pivot may be kBigReach from the removal's point.
    const int64_t cx = cell(p[0]), cy = cell(p[1]);
    for (int64_t x = cx - 2; x <= cx + 2; ++x)
        for (int64_t y = cy - 2; y <= cy + 2; ++y) {
            const auto it = g_grid.find(key(x, y));
            if (it != g_grid.end()) nearby.insert(nearby.end(), it->second.begin(), it->second.end());
        }
    bool named = false, bounded = false, has_bounds = false;
    float c[3] = {}, h[3] = {};
    int by_bounds = -1;
    for (const int i : nearby) {
        const Removal& r = g_removals[i];
        const float dx = p[0] - r.at.x, dy = p[1] - r.at.y, dz = p[2] - r.at.z;
        const float flat = std::sqrt(dx * dx + dy * dy);
        const bool close = std::sqrt(flat * flat + dz * dz) <= r.radius + kSlack;
        const bool repivoted = !r.name.empty() && flat <= r.radius + kRepivotFlat && std::fabs(dz) <= r.radius + kRepivotUp;
        const bool maybe_big = !r.name.empty() && flat <= r.radius + kBigReach;
        if (!close && !repivoted && !maybe_big) continue;
        if (!named) {
            names_of(actor, names);
            named = true;
        }
        if (r.name.empty()) {
            if (close && part_of_map(names[0])) return i;
            continue;
        }
        if (std::find(names.begin() + 1, names.end(), r.name) == names.end()) continue;
        if (close || repivoted) return i;
        if (by_bounds >= 0) continue;
        if (!bounded) {
            bounded = true;
            has_bounds = bounds_of(actor, c, h) && std::max(h[0], h[1]) >= kBigHalf;
        }
        if (!has_bounds) continue;
        float off_flat = 0, off_up = 0;
        outside(r.at, c, h, &off_flat, &off_up);
        if (off_flat <= r.radius + 0.5f && off_up <= r.radius + kBigUp) by_bounds = i;
    }
    return by_bounds;
}

void release(Seen& s) {
    if (s.removal >= 0) --g_hits[s.removal];
    s.removal = -1;
}

int32_t slot_of(const Seen& s) { return static_cast<int32_t>(&s - g_seen.data()); }

// A component gone: its hidden copies went with it.
void forget_copies(int32_t slot) {
    const auto it = g_copies.find(slot);
    if (it == g_copies.end()) return;
    for (const auto& [removal, hidden] : it->second.removals) g_hits[static_cast<size_t>(removal)] -= hidden;
    g_copies.erase(it);
}

void drop(Seen& s) {
    release(s);
    if (s.kind == kCopies) forget_copies(slot_of(s));
    s = Seen{};
}

void take(Seen& s, uintptr_t object) {
    drop(s);
    s.object = object;
    s.cls = ue::class_of(object);
    const bool live = !(mem::field<uint32_t>(object, off::kUeObjectFlags) & off::kUeObjectNotLive);
    const uint8_t mesh = g_mesh_component_class ? mesh_kind_of(s.cls) : 0;
    if (live && is_actor_class(s.cls)) {
        s.kind = kActor;
    } else if (live && mesh == 1) {
        s.kind = kPiece;  // its mesh is read when judged: it may come after the component
    } else if (live && mesh == 2) {
        s.kind = kCopies;
    } else {
        s.kind = kOther;
    }
}

bool prepare() {
    if (!ue::ready()) return false;
    if (!g_actor_class) g_actor_class = ue::find_class("Actor");
    if (!g_mesh_component_class) {
        g_mesh_component_class = ue::find_class("StaticMeshComponent");
        g_instanced_class = ue::find_class("InstancedStaticMeshComponent");
    }
    return g_actor_class != 0;
}

// A piece: judged when new, moved or after a new removal, only if a removal has its mesh's name at all.
void judge_piece(Seen& s, uintptr_t object, const std::unordered_set<uintptr_t>& protect, Result& r) {
    if (ue::class_of(object) != s.cls) {
        take(s, object);
        if (s.kind != kPiece) return;
    }
    if (!s.mesh) {
        const uintptr_t mesh = mem::field<uintptr_t>(object, off::kUeStaticMesh);
        if (!mesh) return;
        s.mesh = hash_of(without_prefix(lower(ue::name_of(mesh))));
    }
    if (!g_names.count(s.mesh)) return;
    // Only a piece of a bigger actor: an actor's root is judged with the actor.
    const uintptr_t owner = ue::outer_of(object);
    if (!owner || !is_actor_class(ue::class_of(owner)) || mem::field<uintptr_t>(owner, off::kUeRootComponent) == object) {
        s.kind = kOther;
        return;
    }
    const float* t = reinterpret_cast<const float*>(object + off::kUeComponentToWorld + off::kUeTranslation);
    const float p[3] = {t[0] / 100.0f, -t[1] / 100.0f, t[2] / 100.0f};
    const bool placed = p[0] != 0 || p[1] != 0 || p[2] != 0;
    if (!placed || protect.count(ue::outer_of(object))) {
        if (s.removal >= 0) {
            release(s);
            set_piece_hidden(s, object, false);
            ++r.pieces_back;
        }
        s.epoch = 0;
        return;
    }
    if (s.epoch != g_epoch || p[0] != s.at[0] || p[1] != s.at[1] || p[2] != s.at[2]) {
        const int k = covering_piece(s.mesh, p);
        std::memcpy(s.at, p, sizeof(p));
        s.epoch = g_epoch;
        if (k < 0) {
            if (s.removal >= 0) {
                release(s);
                set_piece_hidden(s, object, false);
                ++r.pieces_back;
            }
            return;
        }
        if (s.removal < 0) ++r.new_pieces;
        if (s.removal != k) {
            release(s);
            s.removal = k;
            ++g_hits[k];
        }
    }
    if (s.removal < 0) return;
    set_piece_hidden(s, object, true);
    ++r.pieces;
}

// UInstancedStaticMeshComponent's functions (UE 4.26 layouts, checked once).
struct alignas(16) TransformCall {  // GetInstanceTransform / UpdateInstanceTransform
    int32_t index = 0;
    uint8_t pad[12] = {};
    Xform xform = {};
    uint8_t flags[4] = {};  // Get: bWorldSpace, ReturnValue; Update: bWorldSpace, bMarkRenderStateDirty, bTeleport, ReturnValue
    uint8_t tail[12] = {};
};
static_assert(sizeof(TransformCall) == 80);
struct NearCall {  // GetInstancesOverlappingSphere
    float centre[3] = {};
    float radius = 0;
    uint8_t world = 1;
    uint8_t pad[7] = {};
    ue::Array<int32_t> out;
};
static_assert(sizeof(NearCall) == 40);

bool copies_known(uintptr_t component) {
    static int known = -1;
    if (known < 0) {
        known = ue::params_size(component, "GetInstanceTransform") == sizeof(TransformCall) &&
                ue::params_size(component, "UpdateInstanceTransform") == sizeof(TransformCall) &&
                ue::params_size(component, "GetInstancesOverlappingSphere") == sizeof(NearCall);
        if (!known) SLOG("buildings: instanced meshes have other functions here: their copies are left");
    }
    return known == 1;
}

bool transform_of(uintptr_t component, int32_t index, bool world, Xform& out) {
    TransformCall c;
    c.index = index;
    c.flags[0] = world;
    if (!ue::call(component, "GetInstanceTransform", &c, sizeof(c)) || !c.flags[1]) return false;
    out = c.xform;
    return true;
}

bool set_transform(uintptr_t component, int32_t index, const Xform& local) {
    TransformCall c;
    c.index = index;
    c.xform = local;
    c.flags[1] = 1;  // the render state
    c.flags[2] = 1;  // teleport
    return ue::call(component, "UpdateInstanceTransform", &c, sizeof(c)) && c.flags[3];
}

// A component's bounds in SA's metres (KismetSystemLibrary::GetComponentBounds): centre and the sphere's radius.
bool sphere_of(uintptr_t component, float centre[3], float* radius) {
    static uintptr_t library = 0;
    static int known = -1;
    if (known < 0) {
        library = ue::default_object("KismetSystemLibrary");
        known = library && ue::params_size(library, "GetComponentBounds") == 40;
    }
    if (known != 1) return false;
    struct {
        uintptr_t component;
        float origin[3], extent[3], radius;
        uint32_t pad;
    } p{component, {}, {}, 0, 0};
    static_assert(sizeof(p) == 40);
    if (!ue::call(library, "GetComponentBounds", &p, sizeof(p)) || !(p.radius > 0)) return false;
    centre[0] = p.origin[0] / 100.0f;
    centre[1] = -p.origin[1] / 100.0f;
    centre[2] = p.origin[2] / 100.0f;
    *radius = p.radius / 100.0f;
    return true;
}

// The copies of a component within the removal's reach (as close as an actor would be, or straight above or below)
// hidden: how many are hidden now.
int hide_copies_near(uintptr_t component, int32_t removal, Result& r) {
    const Removal& m = g_removals[static_cast<size_t>(removal)];
    NearCall q;
    q.centre[0] = m.at.x * 100.0f;
    q.centre[1] = -m.at.y * 100.0f;
    q.centre[2] = m.at.z * 100.0f;
    q.radius = (m.radius + kRepivotUp) * 100.0f;
    if (!ue::call(component, "GetInstancesOverlappingSphere", &q, sizeof(q))) return 0;
    int hidden = 0;
    for (int32_t n = 0; n < q.out.count; ++n) {
        const int32_t index = q.out.data[n];
        Xform world, local;
        if (!transform_of(component, index, true, world)) continue;
        const float dx = world.translation[0] / 100.0f - m.at.x, dy = -world.translation[1] / 100.0f - m.at.y,
                    dz = world.translation[2] / 100.0f - m.at.z;
        const float flat = std::sqrt(dx * dx + dy * dy);
        if (std::sqrt(flat * flat + dz * dz) > m.radius + kSlack &&
            (flat > m.radius + kRepivotFlat || std::fabs(dz) > m.radius + kRepivotUp))
            continue;
        if (!transform_of(component, index, false, local)) continue;
        if (local.scale[0] == 0 && local.scale[1] == 0 && local.scale[2] == 0) {
            ++hidden;  // by us before
            continue;
        }
        // Scale 0 where it stands: the cluster tree takes it as it is, and the copy's own collision goes (UE's
        // instanced components drop a copy's body at scale 0).
        Xform none = local;
        none.scale[0] = none.scale[1] = none.scale[2] = 0;
        if (!set_transform(component, index, none)) continue;
        ++hidden;
        ++r.new_copies;
    }
    gamefiles::free_memory(q.out.data);
    return hidden;
}

// An instanced component: its copies against the removals of its mesh's model.
void judge_copies(Seen& s, uintptr_t object, Result& r) {
    if (ue::class_of(object) != s.cls) {
        take(s, object);
        if (s.kind != kCopies) return;
    }
    if (g_copies_broken) return;
    if (!s.mesh) {
        const uintptr_t mesh = mem::field<uintptr_t>(object, off::kUeStaticMesh);
        if (!mesh) return;
        s.mesh = hash_of(without_prefix(lower(ue::name_of(mesh))));
    }
    if (!g_names.count(s.mesh)) return;
    const int32_t slot = slot_of(s);
    Copies& c = g_copies[slot];
    const bool fresh = c.judged < g_removals.size();
    for (size_t i = c.judged; i < g_removals.size(); ++i)  // a removal of any model: actors of the map only
        if (g_name_hashes[i] == s.mesh) c.removals.emplace_back(static_cast<int32_t>(i), 0);
    c.judged = g_removals.size();
    if (fresh || (g_scans + static_cast<uint32_t>(slot)) % kCopiesLookEvery == 0) {
        if (!copies_known(object)) {
            g_copies_broken = true;
            return;
        }
        float centre[3] = {}, reach = 0;
        const bool bounded = sphere_of(object, centre, &reach);
        for (auto& [removal, hidden] : c.removals) {
            // Its copies are within its bounds: a removal away from them covers none (unless it did before).
            const Removal& m = g_removals[static_cast<size_t>(removal)];
            if (bounded && !hidden && distance(centre, m.at) > reach + m.radius + kRepivotUp) continue;
            const int now = hide_copies_near(object, removal, r);
            g_hits[static_cast<size_t>(removal)] += now - hidden;
            hidden = now;
        }
    }
    for (const auto& [removal, hidden] : c.removals) r.copies += hidden;
}

void scan_inner(Result& r) {
    if (!prepare()) return;
    const uintptr_t chunks = mem::at<uintptr_t>(off::kUeObjects);
    const int32_t count = mem::at<int32_t>(off::kUeObjectCount);
    if (!chunks || count <= 0) return;
    r.ran = true;
    if (g_seen.size() < static_cast<size_t>(count)) g_seen.resize(count);
    ++g_scans;
    std::unordered_set<uintptr_t> protect;
    collect_protected(protect);
    for (int32_t i = 0; i < count; ++i) {
        Seen& s = g_seen[i];
        const uintptr_t chunk = reinterpret_cast<const uintptr_t*>(chunks)[i >> 16];
        uintptr_t object = 0;
        if (chunk) {
            const uintptr_t item = chunk + static_cast<uintptr_t>(i & 0xffff) * off::kUeObjectItemSize;
            if (!(mem::field<uint32_t>(item, off::kUeItemFlags) & off::kUeItemDying)) object = mem::field<uintptr_t>(item, 0);
        }
        if (!object) {
            if (s.kind != kFree) drop(s);
            continue;
        }
        if (s.object != object) take(s, object);
        if (s.kind == kPiece) {
            judge_piece(s, object, protect, r);
            continue;
        }
        if (s.kind == kCopies) {
            judge_copies(s, object, r);
            continue;
        }
        if (s.kind != kActor) continue;
        if (ue::class_of(object) != s.cls) take(s, object);  // another object where one was
        if (s.kind != kActor) continue;
        float p[3];
        const bool placed = ue::actor_position(object, p) && (p[0] != 0 || p[1] != 0 || p[2] != 0);
        if (!placed || protect.count(object)) {
            if (s.removal >= 0) {
                release(s);
                set_hidden(object, false);
                ++r.shown_again;
            }
            s.epoch = 0;
            continue;
        }
        if (s.epoch != g_epoch || p[0] != s.at[0] || p[1] != s.at[1] || p[2] != s.at[2]) {
            const int k = covering(object, p);
            std::memcpy(s.at, p, sizeof(p));
            s.epoch = g_epoch;
            if (k < 0) {
                if (s.removal >= 0) {
                    release(s);
                    set_hidden(object, false);
                    ++r.shown_again;
                }
                continue;
            }
            if (s.removal < 0) ++r.new_ones;
            if (s.removal != k) {
                release(s);
                s.removal = k;
                ++g_hits[k];
            }
        }
        if (s.removal < 0) continue;
        set_hidden(object, true);  // nothing to do for Unreal when it is hidden already
        ++r.hidden;
    }
}

bool guarded_scan(Result* r) {
    __try {
        scan_inner(*r);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void describe_inner(size_t removal, float range) {
    const Removal& m = g_removals[removal];
    int told = 0;
    std::vector<std::string> names;
    for (const Seen& s : g_seen) {
        if (s.kind != kActor || !s.epoch || told >= 6) continue;
        const float d = distance(s.at, m.at);
        if (d > range) continue;
        names_of(s.object, names);
        SLOG("buildings:   %.2f m from it: %s '%s'%s%s at %.2f %.2f %.2f", d, ue::name_of(s.cls).c_str(),
             ue::name_of(s.object).c_str(), names.size() > 3 ? ", mesh " : "", names.size() > 3 ? names[3].c_str() : "",
             s.at[0], s.at[1], s.at[2]);
        ++told;
    }
    if (!told) SLOG("buildings:   no actor within %.0f m of it", range);
    if (m.name.empty() || m.name == "#missing") return;
    // Where this game keeps that model: the actors of its name within 80 m, sideways.
    int named = 0;
    for (const Seen& s : g_seen) {
        if (s.kind != kActor || !s.epoch || named >= 3) continue;
        const float dx = s.at[0] - m.at.x, dy = s.at[1] - m.at.y;
        if (dx * dx + dy * dy > 80.0f * 80.0f) continue;
        names_of(s.object, names);
        if (std::find(names.begin() + 1, names.end(), m.name) == names.end()) continue;
        float c[3] = {}, h[3] = {};
        const bool b = bounds_of(s.object, c, h);
        SLOG("buildings:   one of its name %.2f m away: %s '%s' at %.2f %.2f %.2f, bounds %s%.1f %.1f %.1f +- %.1f %.1f %.1f",
             distance(s.at, m.at), ue::name_of(s.cls).c_str(), ue::name_of(s.object).c_str(), s.at[0], s.at[1], s.at[2],
             b ? "" : "(none) ", c[0], c[1], c[2], h[0], h[1], h[2]);
        ++named;
    }
    if (!named) SLOG("buildings:   none of its name within 80 m");
    // Pieces of bigger actors with its mesh, within 200 m.
    const uint32_t mesh = hash_of(m.name);
    int pieces = 0;
    for (const Seen& s : g_seen) {
        if (s.kind != kPiece || s.mesh != mesh || !s.epoch || pieces >= 3) continue;
        const float dx = s.at[0] - m.at.x, dy = s.at[1] - m.at.y;
        if (dx * dx + dy * dy > 200.0f * 200.0f) continue;
        const uintptr_t owner = ue::outer_of(s.object);
        SLOG("buildings:   a piece with its mesh %.2f m away: %s '%s' of %s '%s', at %.2f %.2f %.2f", distance(s.at, m.at),
             ue::name_of(s.cls).c_str(), ue::name_of(s.object).c_str(), owner ? ue::name_of(ue::class_of(owner)).c_str() : "-",
             owner ? ue::name_of(owner).c_str() : "-", s.at[0], s.at[1], s.at[2]);
        ++pieces;
    }
    if (!pieces) SLOG("buildings:   no piece with its mesh within 200 m");
    // Then any mesh component with its mesh, however far and whoever has it (this game may keep it far from SA's
    // place, as an actor's root, or not in an actor at all).
    if (!pieces) {
        int elsewhere = 0;
        for (const Seen& s : g_seen) {
            if ((s.kind != kOther && s.kind != kPiece && s.kind != kCopies) || s.mesh != mesh || elsewhere >= 3 ||
                ue::class_of(s.object) != s.cls)
                continue;
            const float* t = reinterpret_cast<const float*>(s.object + off::kUeComponentToWorld + off::kUeTranslation);
            const float at[3] = {t[0] / 100.0f, -t[1] / 100.0f, t[2] / 100.0f};
            const uintptr_t owner = ue::outer_of(s.object);
            const bool actor = owner && is_actor_class(ue::class_of(owner));
            const bool root = actor && mem::field<uintptr_t>(owner, off::kUeRootComponent) == s.object;
            float c[3] = {}, radius = 0;
            const bool bounded = sphere_of(s.object, c, &radius);
            SLOG("buildings:   one with its mesh %.0f m away: %s '%s' at %.2f %.2f %.2f%s, bounds %s%.1f %.1f %.1f r %.1f; "
                 "of %s '%s'%s",
                 distance(at, m.at), ue::name_of(s.cls).c_str(), ue::name_of(s.object).c_str(), at[0], at[1], at[2],
                 s.kind == kCopies ? " (instanced)" : "", bounded ? "" : "(none) ", c[0], c[1], c[2], radius,
                 owner ? ue::name_of(ue::class_of(owner)).c_str() : "-", owner ? ue::name_of(owner).c_str() : "-",
                 root ? ", its root" : actor ? "" : ", not an actor");
            ++elsewhere;
        }
        if (!elsewhere) SLOG("buildings:   no mesh component with its mesh at all now");
    }
    // Instanced meshes with copies there, whatever their mesh: what this game draws in that place.
    int told_copies = 0, asked = 0;
    for (const Seen& s : g_seen) {
        if (s.kind != kCopies || told_copies >= 4 || asked >= 4000 || g_copies_broken || !copies_known(s.object)) continue;
        ++asked;
        NearCall q;
        q.centre[0] = m.at.x * 100.0f;
        q.centre[1] = -m.at.y * 100.0f;
        q.centre[2] = m.at.z * 100.0f;
        q.radius = (m.radius + kRepivotUp) * 100.0f;
        if (!ue::call(s.object, "GetInstancesOverlappingSphere", &q, sizeof(q))) continue;
        const int32_t count = q.out.count;
        gamefiles::free_memory(q.out.data);
        if (count <= 0) continue;
        const uintptr_t drawn = mem::field<uintptr_t>(s.object, off::kUeStaticMesh);
        const uintptr_t owner = ue::outer_of(s.object);
        SLOG("buildings:   %d copies of instanced %s within %.0f m: %s '%s' of %s '%s'", count,
             drawn ? ue::name_of(drawn).c_str() : "-", m.radius + kRepivotUp, ue::name_of(s.cls).c_str(),
             ue::name_of(s.object).c_str(), owner ? ue::name_of(ue::class_of(owner)).c_str() : "-",
             owner ? ue::name_of(owner).c_str() : "-");
        ++told_copies;
    }
    if (!told_copies && !g_copies_broken) SLOG("buildings:   no instanced copies within %.0f m", m.radius + kRepivotUp);
}

bool guarded_describe(size_t removal, float range) {
    __try {
        describe_inner(removal, range);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

void add(const Removal& removal) {
    const int i = static_cast<int>(g_removals.size());
    g_removals.push_back(removal);
    const uint32_t name = removal.name.empty() || removal.name == "#missing" ? 0 : hash_of(removal.name);
    g_name_hashes.push_back(name);
    if (name) g_names.insert(name);
    g_hits.push_back(0);
    if (removal.radius + kSlack > kCell) g_big.push_back(i);
    else g_grid[key(cell(removal.at.x), cell(removal.at.y))].push_back(i);
    ++g_epoch;
}

Result scan() {
    Result r;
    if (g_broken || g_removals.empty()) return r;
    if (!guarded_scan(&r)) {
        g_broken = true;
        SLOG("buildings: reading Unreal's objects failed: the map's actors are left as they are from now on");
        return Result{};
    }
    return r;
}

int covers(size_t removal) { return removal < g_hits.size() ? g_hits[removal] : 0; }

void describe_near(size_t removal, float range) {
    if (g_broken || removal >= g_removals.size()) return;
    if (!guarded_describe(removal, range)) g_broken = true;
}

}  // namespace sampde::mapactors
