#include "game/mapactors.h"

#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "game/gamefiles.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/pool.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"

namespace sampde::mapactors {
namespace {

constexpr float kCell = 32.0f;   // the grid of the small removals; bigger ones are tried against every actor
constexpr float kSlack = 0.05f;  // the actors stand where the original map has its entities, give or take this
// ... but not all: the DE moved the pivots of some models up or down (bevtree1 0.9 m down, vgs_palm03 0.56 m up), not
// sideways. An actor of the removal's model within this, straight up or down, is it.
constexpr float kRepivotFlat = 0.05f, kRepivotUp = 3.0f;
// Some it moved sideways too (veg_palmkb3 0.6 m, new_bushtest 2.8 m): an actor of the model this near is the
// removal's if the game's own entity nearest to it is one that was removed; not knowing that, only within kMovedAlone.
constexpr float kMovedFlat = 3.0f, kMovedUp = 4.0f, kMovedAlone = 1.0f;
// 345 pieces of this map (Pershing Square, roads, hills) stand at 0, 0, 0 with their place in the mesh itself: a pivot
// this far from the actor's bounds says nothing, the bounds that hold the removal's point do.
constexpr float kBakedFar = 50.0f, kBakedSlack = 0.5f, kBakedUp = 10.0f;
// What the DE alone has on its buildings (lamps, flowers, cameras, bits of roofs) goes with the building: within the
// bounds of what a removal hides, give or take these; a carrier wider than kCarrierHalf is ground, not a building.
constexpr float kOnFlat = 0.5f, kOnBelow = 1.0f, kOnAbove = 3.0f, kCarrierHalf = 100.0f, kStayRange = 150.0f;
// A seat stands beside what it belongs to (a slot machine, a card table): within this of the bounds of a piece of
// furniture, something not wider and not flatter than this.
constexpr float kSeatAway = 1.0f, kSeatUp = 2.5f, kFurnitureHalf = 6.0f, kFurnitureLow = 0.2f, kSeatRange = 8.0f;
constexpr float kInterior = 600.0f;  // above this the interiors are: their lamps stay, they light the room
constexpr int kSlices = 6;           // a look over Unreal's objects is spread over as many calls
constexpr uint32_t kLaterMesh = 2, kLaterEntity = 20;  // looks to wait for a mesh, for an entity of the game

// kPiece: a static mesh component, judged by its own mesh and place. Some of this game's map is not an actor per
// entity: a piece of a bigger one.
// kCopies: an instanced static mesh component, one mesh drawn at many places: its copies a removal covers are hidden
// one by one.
// kRoot: a mesh component that is its actor's root or in no actor: judged with the actor, if at all.
enum Kind : uint8_t { kFree, kOther, kRoot, kActor, kPiece, kCopies };

// What a slot of Unreal's object array held at the last look: all the look needs of most of them.
struct Slot {
    uintptr_t object = 0;
    int32_t seen = -1;  // of an actor or a mesh component: where in g_store
    Kind kind = kFree;
};
std::vector<Slot> g_slots;

struct Box {  // in SA's metres
    float c[3] = {}, h[3] = {};
    float area() const { return h[0] * h[1]; }
};

// And more of actors and mesh components.
struct Seen {
    int32_t slot = -1;  // -1: free
    uintptr_t object = 0;
    uintptr_t cls = 0;
    float at[3] = {};
    uint32_t epoch = 0;    // of the removals it was judged against; 0: to judge
    uint32_t again = 0;    // the look from which it is judged again though nothing of it changed; 0: no need
    int32_t removal = -1;  // the removal that covers it: hidden by us
    uint8_t asked = 0;     // looks at its bounds that found none yet
    uint8_t collision = 0xFF;  // a hidden piece's own collision before, 0xFF: not taken away
    bool extra = false;        // an actor only the DE has: goes with what it stands on
    bool gone = false;         // ... and did: hidden by us
    bool carrier = false;      // a building or a part of one: things stand on it
    bool seat = false;         // by its names
    uint32_t mesh = 0;         // the hash of its mesh's name (without SM_), 0 none (yet)
    uintptr_t mesh_object = 0;  // whose name that is
    uint32_t cls_name = 0, name = 0;  // an actor's: the hashes of its class's and its own name, without their prefixes
};

std::vector<Removal> g_removals;
std::vector<uint32_t> g_name_hashes;  // per removal: of its model's name, 0 any
std::unordered_set<uint32_t> g_names;  // the hashes of the removals' model names
std::vector<int> g_hits;  // per removal: actors it covers
std::unordered_map<uint64_t, std::vector<int>> g_grid;
std::vector<int> g_big;
std::vector<int> g_any;                                    // removals of any model
std::unordered_map<uint32_t, std::vector<int>> g_by_name;  // removals by their model's name
std::unordered_map<uint32_t, int> g_models;                // SA's models by the hash of their name
Nearest g_nearest = nullptr;
uint32_t g_epoch = 1;
std::deque<Seen> g_store;
std::vector<int32_t> g_store_free;
std::unordered_map<int32_t, Box> g_boxes;  // the bounds of actors asked for, by slot
std::unordered_set<int32_t> g_extras;      // the slots with Seen::extra
std::unordered_set<int32_t> g_carriers;    // ... with Seen::carrier
bool g_extras_dirty = false;               // what they stand on, or they themselves, changed
int32_t g_next = 0;                        // where the next slice of the look starts
bool g_whole = true;                       // the next look is a whole one: new removals
Result g_pass;                             // of the look under way
uintptr_t g_actor_class = 0, g_mesh_component_class = 0, g_instanced_class = 0, g_custom_class = 0;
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

uint32_t hash_of(const std::string& text) {  // FNV-1a, never 0
    uint32_t h = 2166136261u;
    for (const char c : text) h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    return h ? h : 1;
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

// What may go with the building it stands on: what draws something there, not what makes the light, the air and the
// sound of a whole place, or what the game's scripts use.
bool goes_along(const std::string& cls) {
    for (const char* is : {"gtastaticmeshactor", "staticmeshactor", "iplmapactor", "skeletalmeshactor", "gtaenveffect",
                           "gtaroadsign", "decalactor"})
        if (cls == is) return true;
    if (cls.rfind("bp_", 0) != 0) return false;
    for (const char* no : {"postprocess", "fog", "volume", "capture", "sky", "water", "grid", "audio", "sound", "pickup",
                           "vehicle", "veh_", "ped", "player", "weapon", "projectile", "camera", "upgradepart",
                           "spawnedbreakable"})
        if (cls.find(no) != std::string::npos) return false;
    return true;
}

// What its class says of an actor, read once a class.
struct ClassInfo {
    int32_t text = -1;      // its name in the name pool: another one means another class at that address
    uint32_t name = 0;      // the hash of its name without BP_ and _C
    bool of_map = false;    // goes with a removal of any model
    bool goes = false;      // goes with the building it stands on, if only the DE has it
    bool lamp = false;
    bool carrier = false;   // buildings are made of these
    bool by_hand = false;   // placed by the DE's makers, not made of SA's map
    bool custom = false;    // the DE's own furniture, with an entity of its own on the game's side (GTACustomEntity)
    bool seat = false;
};
std::unordered_map<uintptr_t, ClassInfo> g_classes;

bool is_seat(const std::string& name) {
    for (const char* seat : {"chair", "stool", "seat"})
        if (name.find(seat) != std::string::npos) return true;
    return false;
}

const ClassInfo& info_of(uintptr_t cls) {
    ClassInfo& c = g_classes[cls];
    const int32_t index = mem::field<int32_t>(cls, off::kUeName);
    if (c.name && c.text == index) return c;
    std::string text = lower(ue::name_of(cls));
    if (text.size() > 2 && text.compare(text.size() - 2, 2, "_c") == 0) text.resize(text.size() - 2);
    c.text = index;
    c.name = hash_of(without_prefix(text));
    c.of_map = part_of_map(text);
    c.goes = goes_along(text);
    c.lamp = text.find("light") != std::string::npos;
    c.by_hand = text == "gtastaticmeshactor";
    c.carrier = c.by_hand || text == "iplmapactor";
    c.custom = false;
    for (uintptr_t k = cls; k && g_custom_class && !c.custom; k = mem::field<uintptr_t>(k, off::kUeSuper))
        c.custom = k == g_custom_class;
    c.seat = is_seat(text);
    return c;
}

// The name of a component's mesh; it may come after the component, and another may take its place.
void read_mesh(Seen& s, uintptr_t component) {
    const uintptr_t mesh = mem::field<uintptr_t>(component, off::kUeStaticMesh);
    if (mesh == s.mesh_object) return;
    s.mesh_object = mesh;
    const std::string name = mesh ? lower(ue::name_of(mesh)) : std::string();
    s.mesh = mesh ? hash_of(without_prefix(name)) : 0;
    s.seat = s.seat || is_seat(name);
}

// The names an actor may give its model by: its class (BP_<model>_C), itself (SM_<model>, Dyn_<model>), the mesh of
// its root (SM_<model>). False: its root may still get its mesh.
bool read_names(Seen& s, uintptr_t actor) {
    if (!s.name) {
        const std::string name = lower(ue::name_of(actor));
        s.cls_name = info_of(s.cls).name;
        s.name = hash_of(without_prefix(name));
        s.seat = info_of(s.cls).seat || is_seat(name);
    }
    const uintptr_t root = mem::field<uintptr_t>(actor, off::kUeRootComponent);
    if (!root || !g_mesh_component_class || !ue::is_a(root, g_mesh_component_class)) return true;
    read_mesh(s, root);
    return s.mesh != 0;
}

bool goes_by(const Seen& s, uint32_t name) { return name && (s.name == name || s.cls_name == name || s.mesh == name); }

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
// Returns the world's main level: the one a ped's actor is in; 0: no ped yet.
uintptr_t collect_protected(std::unordered_set<uintptr_t>& out) {
    uintptr_t main_level = 0;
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
            if (!main_level && of.global == off::kPedPool) main_level = ue::outer_of(picture);
        }
    }
    return main_level;
}

int64_t cell(float v) { return static_cast<int64_t>(std::floor(v / kCell)); }
uint64_t key(int64_t x, int64_t y) { return (static_cast<uint64_t>(x) << 32) ^ static_cast<uint32_t>(y); }

float distance(const float p[3], const ped::Vec3& q) {
    const float dx = p[0] - q.x, dy = p[1] - q.y, dz = p[2] - q.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// AActor::SetActorHiddenInGame. The game shows some of its map by itself what was hidden here: a street lamp many times
// a second, whenever it sees to its light. What is hidden here only comes back from here.
using SetHidden = void(__fastcall*)(uintptr_t actor, uint8_t hidden);
SetHidden o_set_hidden = nullptr;
std::unordered_map<uintptr_t, ue::Ref> g_kept;
DWORD g_kept_thread = 0;

}  // namespace

bool kept_hidden(uintptr_t actor) {
    if (g_kept.empty() || GetCurrentThreadId() != g_kept_thread) return false;
    const auto it = g_kept.find(actor);
    if (it == g_kept.end()) return false;
    if (ue::there(it->second)) return true;
    g_kept.erase(it);  // another actor at that address
    return false;
}

void keep_unseen(uintptr_t actor, bool unseen) {
    g_kept_thread = GetCurrentThreadId();
    if (unseen) g_kept.insert_or_assign(actor, ue::ref_to(actor));
    else g_kept.erase(actor);
    ue::call(actor, "SetActorHiddenInGame", &unseen, 1);
}

namespace {

void __fastcall hk_set_hidden(uintptr_t actor, uint8_t hidden) {
    if (hidden || !kept_hidden(actor)) o_set_hidden(actor, hidden);
}

// Hidden in the game and without collision: all of its components, its child actors too. Undone the same way.
void set_hidden(uintptr_t actor, bool hidden) {
    if (hidden) g_kept.insert_or_assign(actor, ue::ref_to(actor));
    else g_kept.erase(actor);
    bool collision = !hidden;
    ue::call(actor, "SetActorHiddenInGame", &hidden, 1);
    ue::call(actor, "SetActorEnableCollision", &collision, 1);
}

// The DE's own furniture is something to run into on the game's side too, a building of its own. The game makes it when
// the camera comes near and anew when it comes back (0x128aa60), so this goes on as long as the actor is hidden.
void set_solid(uintptr_t actor, bool solid) {
    const uintptr_t entity = mem::field<uintptr_t>(actor, off::kUeCustomEntity);
    if (!entity || pool::handle_of(mem::at<pool::Pool*>(off::kBuildingPool), off::kBuildingSize, entity) < 0) return;
    uint32_t& flags = mem::field<uint32_t>(entity, off::kEntityFlags);
    if (!solid) flags &= ~off::kEntityUsesCollision;
    else if (!mem::field<uint8_t>(actor, off::kUeCustomNoCollision)) flags |= off::kEntityUsesCollision;
}

void set_hidden(const Seen& s, bool hidden) {
    set_hidden(s.object, hidden);
    if (info_of(s.cls).custom) set_solid(s.object, !hidden);
}

// The actor's bounds in SA's metres (AActor::GetActorBounds): false while nothing of it has any, its mesh not loaded.
bool bounds_of(uintptr_t actor, Box& box) {
    struct {
        uint8_t colliding_only, pad[3];
        float origin[3], extent[3];
        uint8_t children, tail[3];
    } p{};
    static_assert(sizeof(p) == 32);
    if (!ue::call(actor, "GetActorBounds", &p, sizeof(p))) return false;
    box.c[0] = p.origin[0] / 100.0f;
    box.c[1] = -p.origin[1] / 100.0f;
    box.c[2] = p.origin[2] / 100.0f;
    for (int k = 0; k < 3; ++k) box.h[k] = std::fabs(p.extent[k]) / 100.0f;
    return box.h[0] > 0 || box.h[1] > 0 || box.h[2] > 0;
}

const Box* box_of(int32_t slot, uintptr_t actor) {
    const auto it = g_boxes.find(slot);
    if (it != g_boxes.end()) return &it->second;
    Box box;
    if (!bounds_of(actor, box)) return nullptr;
    return &g_boxes.emplace(slot, box).first->second;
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

// The removal that covers the actor at p, -1 = none. *later: that may change without the actor moving (its mesh, or
// the game's entity it draws, is not there yet): to be judged again in so many looks.
int covering(int32_t slot, const Seen& s, uintptr_t actor, const float p[3], uint32_t* later) {
    const bool named = g_names.count(s.name) || g_names.count(s.cls_name) || (s.mesh && g_names.count(s.mesh));
    const bool of_map = !g_any.empty() && info_of(s.cls).of_map;
    if (!named && !of_map) return -1;
    const bool at_zero = p[0] == 0 && p[1] == 0 && p[2] == 0;  // not placed yet, or its place is in its mesh
    if (!at_zero) {
        static std::vector<int> nearby;
        nearby.assign(g_big.begin(), g_big.end());
        const int64_t cx = cell(p[0]), cy = cell(p[1]);
        for (int64_t x = cx - 1; x <= cx + 1; ++x)
            for (int64_t y = cy - 1; y <= cy + 1; ++y) {
                const auto it = g_grid.find(key(x, y));
                if (it != g_grid.end()) nearby.insert(nearby.end(), it->second.begin(), it->second.end());
            }
        int up = -1, moved = -1;
        float moved_by = 0;
        for (const int i : nearby) {
            const Removal& r = g_removals[static_cast<size_t>(i)];
            const float dx = p[0] - r.at.x, dy = p[1] - r.at.y, dz = std::fabs(p[2] - r.at.z);
            const float flat = std::sqrt(dx * dx + dy * dy);
            const bool close = std::sqrt(flat * flat + dz * dz) <= r.radius + kSlack;
            if (r.name.empty()) {
                if (close && of_map) return i;
                continue;
            }
            if (!named || !goes_by(s, g_name_hashes[static_cast<size_t>(i)])) continue;
            if (close) return i;
            if (flat <= r.radius + kRepivotFlat && dz <= r.radius + kRepivotUp) {
                up = i;
            } else if (flat <= r.radius + kMovedFlat && dz <= r.radius + kMovedUp && (moved < 0 || flat - r.radius < moved_by)) {
                moved = i;
                moved_by = flat - r.radius;
            }
        }
        if (up >= 0) return up;
        if (moved >= 0) {
            const int state = g_nearest ? g_nearest(g_removals[static_cast<size_t>(moved)].model, p, kMovedFlat, kMovedUp) : -1;
            if (state > 0 || (state < 0 && moved_by <= kMovedAlone)) return moved;
            if (state < 0) *later = kLaterEntity;
        }
    }
    const Box* box = box_of(slot, actor);
    if (!box) {
        if (at_zero) *later = kLaterMesh;
        return -1;
    }
    const float reach = std::max({box->h[0], box->h[1], box->h[2]});
    const float dx = p[0] - box->c[0], dy = p[1] - box->c[1], dz = p[2] - box->c[2];
    if (std::sqrt(dx * dx + dy * dy + dz * dz) <= 1.5f * reach + kBakedFar) return -1;
    for (const uint32_t name : {s.name, s.mesh, s.cls_name}) {
        const auto it = g_by_name.find(name);
        if (it == g_by_name.end()) continue;
        for (const int i : it->second) {
            const Removal& r = g_removals[static_cast<size_t>(i)];
            float flat = 0, up = 0;
            outside(r.at, box->c, box->h, &flat, &up);
            if (flat <= r.radius + kBakedSlack && up <= r.radius + kBakedUp) return i;
        }
    }
    if (of_map)
        for (const int i : g_any)
            if (distance(box->c, g_removals[static_cast<size_t>(i)].at) <= g_removals[static_cast<size_t>(i)].radius) return i;
    return -1;
}

Seen& seen_of(int32_t slot) { return g_store[static_cast<size_t>(g_slots[static_cast<size_t>(slot)].seen)]; }

void release(Seen& s) {
    if (s.removal >= 0) --g_hits[static_cast<size_t>(s.removal)];
    s.removal = -1;
}

// A component gone: its hidden copies went with it.
void forget_copies(int32_t slot) {
    const auto it = g_copies.find(slot);
    if (it == g_copies.end()) return;
    for (const auto& [removal, hidden] : it->second.removals) g_hits[static_cast<size_t>(removal)] -= hidden;
    g_copies.erase(it);
}

void drop(int32_t slot) {
    Slot& at = g_slots[static_cast<size_t>(slot)];
    if (at.seen >= 0) {
        Seen& s = seen_of(slot);
        if (at.kind == kActor) {
            g_kept.erase(at.object);
            if (s.removal >= 0 || s.extra || s.carrier) g_extras_dirty = true;
            g_boxes.erase(slot);
            if (s.extra) g_extras.erase(slot);
            if (s.carrier) g_carriers.erase(slot);
        }
        if (at.kind == kCopies) forget_copies(slot);
        release(s);
        s = Seen{};
        g_store_free.push_back(at.seen);
    }
    at = Slot{};
}

void take(int32_t slot, uintptr_t object) {
    drop(slot);
    Slot& at = g_slots[static_cast<size_t>(slot)];
    const uintptr_t cls = ue::class_of(object);
    const bool live = !(mem::field<uint32_t>(object, off::kUeObjectFlags) & off::kUeObjectNotLive);
    const uint8_t mesh = g_mesh_component_class ? mesh_kind_of(cls) : 0;
    at.object = object;
    at.kind = !live ? kOther : is_actor_class(cls) ? kActor : mesh == 1 ? kPiece : mesh == 2 ? kCopies : kOther;
    if (at.kind == kOther) return;
    if (g_store_free.empty()) {
        at.seen = static_cast<int32_t>(g_store.size());
        g_store.emplace_back();
    } else {
        at.seen = g_store_free.back();
        g_store_free.pop_back();
    }
    Seen& s = seen_of(slot);
    s.slot = slot;
    s.object = object;
    s.cls = cls;  // a piece's mesh is read when it is judged: it may come after the component
}

// Another object where one was, at the same address: sorted out anew. False: it is not of that kind any more.
bool still(int32_t slot, uintptr_t object, Kind kind) {
    if (ue::class_of(object) != seen_of(slot).cls) take(slot, object);
    return g_slots[static_cast<size_t>(slot)].kind == kind;
}

bool prepare() {
    if (!ue::ready()) return false;
    if (!g_actor_class) g_actor_class = ue::find_class("Actor");
    if (!g_mesh_component_class) {
        g_mesh_component_class = ue::find_class("StaticMeshComponent");
        g_instanced_class = ue::find_class("InstancedStaticMeshComponent");
        g_custom_class = ue::find_class("GTACustomEntity");
    }
    g_kept_thread = GetCurrentThreadId();
    return g_actor_class != 0;
}

// A piece: judged when new, moved or after a new removal, only if a removal has its mesh's name at all.
void judge_piece(int32_t slot, uintptr_t object, const std::unordered_set<uintptr_t>& protect, Result& r) {
    if (!still(slot, object, kPiece)) return;
    Seen& s = seen_of(slot);
    if (!s.mesh) read_mesh(s, object);
    if (!s.mesh || !g_names.count(s.mesh)) return;
    // Only a piece of a bigger actor: an actor's root is judged with the actor.
    const uintptr_t owner = ue::outer_of(object);
    if (!owner || !is_actor_class(ue::class_of(owner)) || mem::field<uintptr_t>(owner, off::kUeRootComponent) == object) {
        g_slots[static_cast<size_t>(slot)].kind = kRoot;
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
        known = ue::takes(component, "GetInstanceTransform", sizeof(TransformCall)) &&
                ue::takes(component, "UpdateInstanceTransform", sizeof(TransformCall)) &&
                ue::takes(component, "GetInstancesOverlappingSphere", sizeof(NearCall));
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
        known = library && ue::takes(library, "GetComponentBounds", 40);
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
void judge_copies(int32_t slot, uintptr_t object, Result& r) {
    if (!still(slot, object, kCopies) || g_copies_broken) return;
    Seen& s = seen_of(slot);
    if (!s.mesh) read_mesh(s, object);
    if (!s.mesh || !g_names.count(s.mesh)) return;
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

// An actor no removal covers: whether it is something only the DE has, that goes with what it stands on, or a
// building others may stand on. The game's own actors (peds, objects, effects) are in the world's main level, those of
// the map in the levels it loads around the player.
void sort_out(int32_t slot, Seen& s, uintptr_t object, uintptr_t main_level) {
    const ClassInfo& c = info_of(s.cls);
    const uintptr_t level = ue::outer_of(object);
    const bool of_level = level && main_level && level != main_level;
    const bool at_zero = s.at[0] == 0 && s.at[1] == 0 && s.at[2] == 0;
    const bool known = g_models.count(s.name) || g_models.count(s.cls_name) || (s.mesh && g_models.count(s.mesh));
    const bool extra = of_level && !at_zero && c.goes && !g_models.empty() && (!known || c.by_hand || c.custom);
    const bool carrier = of_level && c.carrier && known;
    if (extra != s.extra) {
        if (extra) g_extras.insert(slot);
        else g_extras.erase(slot);
        s.extra = extra;
        g_extras_dirty = true;
    }
    if (carrier != s.carrier) {
        if (carrier) g_carriers.insert(slot);
        else g_carriers.erase(slot);
        s.carrier = carrier;
    }
}

void judge_actor(int32_t slot, uintptr_t object, const std::unordered_set<uintptr_t>& protect, uintptr_t main_level, Result& r) {
    if (!still(slot, object, kActor)) return;
    Seen& s = seen_of(slot);
    float p[3];
    const bool ours = !ue::actor_position(object, p) || protect.count(object);  // no place, or the server's or the game's own
    if (ours) {
        if (s.removal >= 0 || s.gone) {
            if (s.removal >= 0) g_extras_dirty = true;
            release(s);
            s.gone = false;
            set_hidden(s, false);
            ++r.shown_again;
        }
        if (s.extra) g_extras.erase(slot);
        if (s.carrier) g_carriers.erase(slot);
        s.extra = s.carrier = false;
        s.epoch = 0;
        return;
    }
    const bool moved = p[0] != s.at[0] || p[1] != s.at[1] || p[2] != s.at[2];
    if (s.epoch != g_epoch || moved || (s.again && g_scans >= s.again)) {
        if (moved) g_boxes.erase(slot);
        std::memcpy(s.at, p, sizeof(p));
        uint32_t later = read_names(s, object) ? 0 : kLaterMesh;
        const int k = covering(slot, s, object, p, &later);
        s.epoch = g_epoch;
        s.again = later && k < 0 ? g_scans + later : 0;
        if (k < 0 && s.removal >= 0) {
            release(s);
            set_hidden(s, false);
            ++r.shown_again;
            g_extras_dirty = true;
        }
        if (k >= 0) {
            if (s.removal < 0) {
                ++r.new_ones;
                g_extras_dirty = true;
            }
            if (s.removal != k) {
                release(s);
                s.removal = k;
                ++g_hits[static_cast<size_t>(k)];
            }
        }
        sort_out(slot, s, object, main_level);
        if (k >= 0 && s.extra) {
            g_extras.erase(slot);
            s.extra = s.gone = false;
        }
    }
    if (s.removal < 0) return;
    set_hidden(s, true);  // nothing to do for Unreal when it is hidden already
    ++r.hidden;
}

// The buildings that stand, by place: collected for a round of judge_extras.
struct Stays {
    float x, y;
    int32_t slot;
};
std::vector<Stays> g_stays;

bool holds(const Box& b, const float p[3], float above) {
    return std::fabs(p[0] - b.c[0]) <= b.h[0] + kOnFlat && std::fabs(p[1] - b.c[1]) <= b.h[1] + kOnFlat &&
           p[2] >= b.c[2] - b.h[2] - kOnBelow && p[2] <= b.c[2] + b.h[2] + above;
}

// fn(its bounds) for each building that stands within `range` of p, by its place, until fn is true.
template <typename Fn>
bool any_that_stays(const float p[3], float range, Fn&& fn) {
    for (const Stays& b : g_stays) {
        if (std::fabs(b.x - p[0]) > range || std::fabs(b.y - p[1]) > range) continue;
        const Seen& s = seen_of(b.slot);
        const Box* box = ue::alive(s.object, b.slot) ? box_of(b.slot, s.object) : nullptr;
        if (box && fn(*box)) return true;
    }
    return false;
}

// A smaller building that stays holds p too: what is there is that one's.
bool on_what_stays(const float p[3], float area) {
    return any_that_stays(p, kStayRange, [&](const Box& b) { return b.area() < area && holds(b, p, kOnBelow); });
}

// How far p is from a piece of furniture, sideways; far away from anything else.
float beside(const Box& b, const float p[3]) {
    constexpr float kFar = 1000.0f;
    if (std::max(b.h[0], b.h[1]) > kFurnitureHalf || b.h[2] <= kFurnitureLow) return kFar;
    float flat = 0, up = 0;
    outside({p[0], p[1], p[2]}, b.c, b.h, &flat, &up);
    return up <= kSeatUp ? flat : kFar;
}

// A seat goes with the furniture beside it, if none that stays is nearer.
bool seat_goes_with(const Seen& s, const std::vector<const Box*>& gone) {
    float away = kSeatAway + kSlack;
    for (const Box* b : gone) away = std::min(away, beside(*b, s.at));
    return away <= kSeatAway && !any_that_stays(s.at, kSeatRange, [&](const Box& b) { return beside(b, s.at) < away; });
}

bool goes_with(int32_t slot, const Seen& s, const std::vector<const Box*>& gone) {
    const Box* on = nullptr;
    for (const Box* b : gone)
        if ((!on || b->area() < on->area()) && holds(*b, s.at, kOnAbove)) on = b;
    if (!on) return s.seat && seat_goes_with(s, gone);
    if (s.at[2] > kInterior && info_of(s.cls).lamp) return false;
    const Box* own = box_of(slot, s.object);  // none: a light alone
    if (own && own->area() > on->area()) return false;
    for (const uint32_t name : {s.mesh, s.name, s.cls_name}) {  // one of SA's models: not if it draws an entity of SA's map
        if (info_of(s.cls).custom) break;  // it draws its own
        const auto it = g_models.find(name);
        if (it == g_models.end()) continue;
        if (!g_nearest || g_nearest(it->second, s.at, kMovedFlat, kMovedUp) >= 0) return false;
        break;
    }
    return !on_what_stays(s.at, on->area());
}

// What only the DE has on the buildings the removals hide: hidden with them, back with them.
void judge_extras(Result& r) {
    if (g_extras_dirty) {
        g_extras_dirty = false;
        std::vector<const Box*> gone;
        g_stays.clear();
        for (const int32_t slot : g_carriers) {
            Seen& s = seen_of(slot);
            if (s.removal < 0) g_stays.push_back({s.at[0], s.at[1], slot});
            if (s.removal < 0 || !ue::alive(s.object, slot)) continue;
            const Box* box = box_of(slot, s.object);
            if (!box) g_extras_dirty = g_extras_dirty || ++s.asked < 100;  // its mesh is not there yet
            else if (std::max(box->h[0], box->h[1]) <= kCarrierHalf) gone.push_back(box);
        }
        for (const int32_t slot : g_extras) {
            Seen& s = seen_of(slot);
            if (!ue::alive(s.object, slot)) continue;
            const bool goes = goes_with(slot, s, gone);
            if (goes == s.gone) continue;
            s.gone = goes;
            if (goes) ++r.new_extras;
            else set_hidden(s, false), ++r.extras_back;
        }
    }
    for (const int32_t slot : g_extras) {
        const Seen& s = seen_of(slot);
        if (!s.gone || !ue::alive(s.object, slot)) continue;
        set_hidden(s, true);
        ++r.extras;
    }
}

// A slice of a look over Unreal's objects, or a whole look; true when a look is done, its result in g_pass.
bool scan_inner(bool whole) {
    if (!prepare()) return false;
    const uintptr_t chunks = mem::at<uintptr_t>(off::kUeObjects);
    const int32_t count = mem::at<int32_t>(off::kUeObjectCount);
    if (!chunks || count <= 0) return false;
    if (whole || g_next <= 0 || g_next >= count) {
        g_next = 0;
        g_pass = Result{};
        g_pass.ran = true;
        ++g_scans;
    }
    if (g_slots.size() < static_cast<size_t>(count)) g_slots.resize(static_cast<size_t>(count));
    std::unordered_set<uintptr_t> protect;
    const uintptr_t main_level = collect_protected(protect);
    const int32_t to = whole ? count : std::min(count, g_next + count / kSlices + 1);
    for (int32_t i = g_next; i < to; ++i) {
        const Slot& slot = g_slots[static_cast<size_t>(i)];
        const uintptr_t chunk = reinterpret_cast<const uintptr_t*>(chunks)[i >> 16];
        uintptr_t object = 0;
        if (chunk) {
            const uintptr_t item = chunk + static_cast<uintptr_t>(i & 0xffff) * off::kUeObjectItemSize;
            object = mem::field<uintptr_t>(item, 0);
            if (object == slot.object && slot.kind <= kRoot) continue;  // most of them
            if (object && (mem::field<uint32_t>(item, off::kUeItemFlags) & off::kUeItemDying)) object = 0;
        }
        if (!object) {
            if (slot.kind != kFree) drop(i);
            continue;
        }
        if (slot.object != object) take(i, object);
        switch (slot.kind) {
            case kActor: judge_actor(i, object, protect, main_level, g_pass); break;
            case kPiece: judge_piece(i, object, protect, g_pass); break;
            case kCopies: judge_copies(i, object, g_pass); break;
            default: break;
        }
    }
    g_next = to;
    if (to < count) return false;
    g_next = 0;
    judge_extras(g_pass);
    return true;
}

bool guarded_scan(bool whole, bool* done) {
    __try {
        *done = scan_inner(whole);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

std::string mesh_text(const Seen& s) { return s.mesh_object ? ue::name_of(s.mesh_object) : std::string("-"); }

void describe_inner(size_t removal, float range) {
    const Removal& m = g_removals[removal];
    int told = 0;
    for (const Seen& s : g_store) {
        if (s.slot < 0 || !s.name || told >= 6 || !ue::alive(s.object, s.slot)) continue;
        const float d = distance(s.at, m.at);
        if (d > range) continue;
        SLOG("buildings:   %.2f m from it: %s '%s', mesh %s at %.2f %.2f %.2f", d, ue::name_of(s.cls).c_str(),
             ue::name_of(s.object).c_str(), mesh_text(s).c_str(), s.at[0], s.at[1], s.at[2]);
        ++told;
    }
    if (!told) SLOG("buildings:   no actor within %.0f m of it", range);
    if (m.name.empty() || m.name == "#missing") return;
    // Where this game keeps that model: the actors of its name within 80 m, sideways, or with their place in the mesh.
    const uint32_t mesh = hash_of(m.name);
    int named = 0;
    for (const Seen& s : g_store) {
        if (s.slot < 0 || !s.name || !goes_by(s, mesh) || named >= 3 || !ue::alive(s.object, s.slot)) continue;
        const float dx = s.at[0] - m.at.x, dy = s.at[1] - m.at.y;
        const bool at_zero = s.at[0] == 0 && s.at[1] == 0 && s.at[2] == 0;
        if (!at_zero && dx * dx + dy * dy > 80.0f * 80.0f) continue;
        Box b;
        const bool bounded = bounds_of(s.object, b);
        SLOG("buildings:   one of its name %.2f m away: %s '%s' at %.2f %.2f %.2f, bounds %s%.1f %.1f %.1f +- %.1f %.1f %.1f",
             distance(s.at, m.at), ue::name_of(s.cls).c_str(), ue::name_of(s.object).c_str(), s.at[0], s.at[1], s.at[2],
             bounded ? "" : "(none) ", b.c[0], b.c[1], b.c[2], b.h[0], b.h[1], b.h[2]);
        ++named;
    }
    if (!named) SLOG("buildings:   none of its name within 80 m");
    // Pieces of bigger actors with its mesh, within 200 m.
    int pieces = 0;
    for (const Seen& s : g_store) {
        if (s.slot < 0 || s.name || s.mesh != mesh || !s.epoch || pieces >= 3 || !ue::alive(s.object, s.slot)) continue;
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
        for (const Seen& s : g_store) {
            if (s.slot < 0 || s.name || s.mesh != mesh || elsewhere >= 3 || !ue::alive(s.object, s.slot)) continue;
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
                 g_slots[static_cast<size_t>(s.slot)].kind == kCopies ? " (instanced)" : "", bounded ? "" : "(none) ", c[0], c[1], c[2], radius,
                 owner ? ue::name_of(ue::class_of(owner)).c_str() : "-", owner ? ue::name_of(owner).c_str() : "-",
                 root ? ", its root" : actor ? "" : ", not an actor");
            ++elsewhere;
        }
        if (!elsewhere) SLOG("buildings:   no mesh component with its mesh at all now");
    }
    // Instanced meshes with copies there, whatever their mesh: what this game draws in that place.
    int told_copies = 0, asked = 0;
    for (const Seen& s : g_store) {
        if (s.slot < 0 || g_slots[static_cast<size_t>(s.slot)].kind != kCopies || told_copies >= 4 || asked >= 4000 ||
            g_copies_broken || !ue::alive(s.object, s.slot) || !copies_known(s.object))
            continue;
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

bool install() {
    return hooks::attach("AActor::SetActorHiddenInGame", &mem::at<uint8_t>(off::kFnSetActorHidden), off::kSigSetActorHidden,
                         reinterpret_cast<void*>(&hk_set_hidden), reinterpret_cast<void**>(&o_set_hidden));
}

void know_model(const std::string& name, int model) {
    if (!name.empty()) g_models.emplace(hash_of(name), model);
}

void set_nearest(Nearest nearest) { g_nearest = nearest; }

void add(const Removal& removal) {
    const int i = static_cast<int>(g_removals.size());
    g_removals.push_back(removal);
    const uint32_t name = removal.name.empty() || removal.name == "#missing" ? 0 : hash_of(removal.name);
    g_name_hashes.push_back(name);
    if (name) {
        g_names.insert(name);
        g_by_name[name].push_back(i);
    } else if (removal.name.empty()) {
        g_any.push_back(i);
    }
    g_hits.push_back(0);
    if (removal.radius + kSlack > kCell) g_big.push_back(i);
    else g_grid[key(cell(removal.at.x), cell(removal.at.y))].push_back(i);
    ++g_epoch;
    g_whole = true;
}

Result scan(bool whole) {
    if (g_broken || g_removals.empty()) return Result{};
    whole = whole || g_whole;
    g_whole = false;
    bool done = false;
    if (!guarded_scan(whole, &done)) {
        g_broken = true;
        SLOG("buildings: reading Unreal's objects failed: the map's actors are left as they are from now on");
        return Result{};
    }
    return done ? g_pass : Result{};
}

int covers(size_t removal) { return removal < g_hits.size() ? g_hits[removal] : 0; }

void describe_near(size_t removal, float range) {
    if (g_broken || removal >= g_removals.size()) return;
    if (!guarded_describe(removal, range)) g_broken = true;
}

}  // namespace sampde::mapactors
