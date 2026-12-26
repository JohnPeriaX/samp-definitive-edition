#include "game/objects.h"
#include "debuglog.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <unordered_map>
#include <vector>

#include "game/buildings.h"
#include "game/car.h"
#include "game/mapactors.h"
#include "game/materials.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/pictures.h"
#include "game/placement.h"
#include "game/pool.h"
#include "game/sampmodels.h"
#include "game/sight.h"
#include "game/vehicles.h"
#include "game/world.h"
#include "log.h"
#include "net/messages.h"
#include "ui/text.h"

namespace sampde::objects {
namespace {

namespace msg = net::msg;
using ped::Vec3;

constexpr int kMadePerFrame = 40;          // a server sends hundreds at once: they come over a few frames
constexpr ULONGLONG kGiveUpMs = 8000;      // a model that does not load in this time
constexpr float kKeepRotation = -999.0f;   // MoveObject without a rotation
constexpr uintptr_t kObjectSize = 0x248;    // CObject, see limits.cpp
constexpr int kDressedPerFrame = 8;        // objects that get their materials in one frame
constexpr int kTriedPerFrame = 100;        // and those only looked at, as their files or actors are not there yet
constexpr long long kBusyMs = 3;            // and no more after this much time of a frame
// What waits unseen for its materials near the camera (after a teleport, a map coming with the player) goes faster.
constexpr float kNearCamera = 150.0f;
constexpr int kDressedInHaste = 64;
constexpr long long kHasteMs = 12;
// And behind the curtain faster still.
constexpr int kMadeUnseen = 250, kDressedUnseen = 250, kTriedUnseen = 400;
constexpr long long kUnseenMs = 25;
constexpr ULONGLONG kUnseenAtMostMs = 3000;  // then it is seen as it is, if it is of a model of this game's
constexpr float kFrames = 50.0f;           // the game counts speeds per 1/50 s
constexpr int kLimitedPerFrame = 20;       // objects told how far they are seen

struct Object {
    int model = 0;
    Vec3 pos, rot;  // degrees
    uint16_t vehicle = msg::kNobody, player = msg::kNobody, base = msg::kNobody;  // attached to
    Vec3 offset, offset_rot;
    // MoveObject
    bool moving = false, turning = false;
    Vec3 from, to, rot_from, rot_to;
    float seconds = 0;
    double start = 0;  // ms, precise_ms()

    int32_t handle = -1;
    bool asked = false, missing = false, placed = true, attached = false;
    ULONGLONG asked_at = 0;

    std::map<int, msg::ObjectMaterial> materials;  // SetObjectMaterial, by index
    ue::Ref dressed;                               // the actor they are on
    bool redress = false;
    int dress_tries = 0;
    ue::Ref unseen;            // the actor hidden until it has them
    ULONGLONG unseen_at = 0;

    bool own = false;     // a model of SA-MP's own
    bool original = false;  // one of this game's models, drawn with SA's mesh: it has a text, or this game's is off
    bool no_camera = false;  // the server's: the camera goes through it
    int carrier = -1;     // what it was made with, see sampmodels
    float distance = 0;   // the server's, 0 = the model's
    ue::Ref limited;      // the actor that knows how far it is seen
    materials::Own mesh;
};

std::map<int, Object> g_objects;
std::unordered_map<int32_t, int> g_by_handle;  // the server's id by the game's handle
DWORD g_thread = 0;                            // the game's
std::vector<int32_t> g_dropped;  // the game's objects to delete in the next update
bool g_reset = false;
bool g_hurry = false;
PlayerHandle g_player_handle = nullptr;

uintptr_t object_of(int32_t handle) {
    return pool::from_handle(mem::at<pool::Pool*>(off::kObjectPool), kObjectSize, handle);
}

// An object that is to look otherwise than the game makes it is not seen before it does: SA-MP has its materials and
// its own models on it from the start.
void hide_undressed(Object& o, uintptr_t actor) {
    if (!o.own && o.materials.empty() && !materials::known_to_differ(o.model)) return;
    if (ue::same(o.unseen, actor)) return;
    mapactors::keep_unseen(actor, true);
    o.unseen = ue::ref_to(actor);
    o.unseen_at = GetTickCount64();
}

void show(Object& o) {
    if (ue::there(o.unseen)) mapactors::keep_unseen(o.unseen.object, false);
    o.unseen = {};
}

// samp.dll puts its yellow and black question mark where a server asks for a model that neither the game nor SA-MP has.
constexpr int kNoSuchModel = 18631, kModels = 20000;
bool nobody_has(int model) {
    if (model < 0 || model >= kModels) return true;
    return model != kNoSuchModel && !mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8) && !pictures::known_model(model);
}

void forget_handle(Object& o) {
    g_by_handle.erase(o.handle);
    o.handle = -1;
}

void drop(Object& o) {
    if (o.own || o.original) materials::take_off(o.mesh);
    o.original = false;
    show(o);
    if (o.handle >= 0) g_dropped.push_back(o.handle);
    forget_handle(o);
}

bool has_text(const Object& o) {
    for (const auto& [index, m] : o.materials)
        if (m.type == 2) return true;
    return false;
}

materials::Facing facing_of(uintptr_t object) {
    const uintptr_t matrix = object ? mem::field<uintptr_t>(object, off::kEntityMatrix) : 0;
    if (!matrix) return {};
    return {mem::field<float>(matrix, 0x08), mem::field<float>(matrix, 0x18), mem::field<float>(matrix, 0x28)};
}

// SA-MP draws a server's texts on SA's mesh of the model, and its maps fit SA's meshes: an object of a model whose
// mesh this game made otherwise, and any with a text, shows SA's mesh (with this game's materials where it has them).
// So does one that this game draws with several parts, once the server changes its materials: they are SA's.
void dress(int id, Object& o, uintptr_t object, uintptr_t actor, int& dressed) {
    bool original = o.own;
    if (!original) {
        const materials::Geometry geometry = materials::geometry(actor, o.model);
        if (geometry == materials::Geometry::waiting) {
            if (++o.dress_tries <= 600) return;
        } else {
            original = geometry == materials::Geometry::differs || (geometry == materials::Geometry::same && has_text(o)) ||
                       (geometry == materials::Geometry::parts && !o.materials.empty());
        }
    }
    if (!original && o.materials.empty()) {  // this game's mesh as it is
        if (o.original) materials::take_off(o.mesh);
        o.original = false;
        materials::from_both_sides(actor, o.model);
        o.dressed = ue::ref_to(actor);
        o.redress = false;
        o.dress_tries = 0;
        show(o);
        return;
    }
    if (!o.own && o.original && !original) materials::take_off(o.mesh);  // SA's mesh no more
    const materials::Place place = o.own && buildings::removed_in_vain(o.model, {o.pos.x, o.pos.y, o.pos.z})
                                       ? materials::Place::land
                                       : materials::Place::object;
    int text_sort = id;
    if (o.model == 2714) {
        for (const auto& [index, material] : o.materials) {
            if (material.type != 2) continue;
            std::string plain = text::strip_codes(material.text);
            plain.erase(0, plain.find_first_not_of(" \t"));
            const size_t end = plain.find_last_not_of(" \t");
            if (end != std::string::npos) plain.erase(end + 1);
            const bool circle = _stricmp(material.font.c_str(), "Webdings") == 0 && plain == "n";
            if (!circle) text_sort += 65536;  // text above a separate Webdings circle
            break;
        }
    }
    materials::Result result =
        original ? materials::apply_own(actor, o.model, o.materials, o.distance, o.mesh, facing_of(object), place, text_sort)
                 : materials::apply(actor, o.model, o.materials);
    if (!o.own) {
        o.original = original;
        if (original && result == materials::Result::failed) {  // no SA mesh to show: this game's then
            materials::take_off(o.mesh);
            o.original = false;
            result = materials::apply(actor, o.model, o.materials);
        }
    }
    if (result == materials::Result::waiting) return;
    if (result == materials::Result::not_ready && ++o.dress_tries <= 600) return;
    if (result == materials::Result::done) {
        ++dressed;
    } else {
        static int told = 0;
        if (told++ < 40) SLOG("objects: object %d (model %d) takes no materials", id, o.model);
        if (o.own) {  // better nothing than the model that should have carried it
            drop(o);
            o.missing = result != materials::Result::not_ready || !sampmodels::next_carrier(o.carrier);
        }
    }
    if (!o.own && !o.original) materials::from_both_sides(actor, o.model);
    o.dressed = ue::ref_to(actor);
    o.redress = false;
    o.dress_tries = 0;
    show(o);
}

uintptr_t actor_of(uintptr_t object) { return object ? mem::field<uintptr_t>(object, off::kEntityRwObject) : 0; }

Vec3 vec(const msg::Vec& v) { return {v.x, v.y, v.z}; }

Vec3 lerp(const Vec3& a, const Vec3& b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

float length(const Vec3& a, const Vec3& b) {
    const float dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// GetTickCount64 goes in steps of 15.6 ms: a moving object stood still in one frame and jumped in the next.
double precise_ms() {
    static LARGE_INTEGER frequency{};
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
}

// Where a moving object is now; false once it has arrived.
bool step(Object& o) {
    const float t = o.seconds > 0 ? std::min(1.0f, static_cast<float>((precise_ms() - o.start) / 1000.0) / o.seconds) : 1.0f;
    o.pos = lerp(o.from, o.to, t);
    if (o.turning) o.rot = motion::turned(o.rot_from, o.rot_to, t);
    return t < 1.0f;
}

// As SA-MP does it. The command for the place (01BC) would also take away the cars and people who stand there. A moving
// object says how fast it is: what stands on it goes with it.
void put(const Object& o, uintptr_t object) {
    using Teleport = void(__fastcall*)(uintptr_t, const Vec3*, bool);
    mem::field<Teleport>(mem::field<uintptr_t>(object, 0), off::kVtTeleport)(object, &o.pos, false);
    native::Command(0x0453).i(o.handle).f(o.rot.x).f(o.rot.y).f(o.rot.z).run();  // set_object_rotation
    Vec3 speed, turn;
    if (o.moving && o.seconds > 0) {
        const float part = 1.0f / (o.seconds * kFrames);
        speed = {(o.to.x - o.from.x) * part, (o.to.y - o.from.y) * part, (o.to.z - o.from.z) * part};
        if (o.turning) turn.z = (o.rot_to.z - o.rot_from.z) * part * 3.14159265f / 180.0f;
    }
    mem::field<Vec3>(object, off::kPhysicalSpeed) = speed;
    mem::field<Vec3>(object, off::kPhysicalTurnSpeed) = turn;
}

bool attach(Object& o) {
    if (o.base != msg::kNobody) {
        const auto base = g_objects.find(o.base);
        if (base == g_objects.end() || base->second.handle < 0) return false;
        native::Command(0x069A).i(o.handle).i(base->second.handle).f(o.offset.x).f(o.offset.y).f(o.offset.z)
            .f(o.offset_rot.x).f(o.offset_rot.y).f(o.offset_rot.z).run();  // attach_object_to_object
        return true;
    }
    if (o.vehicle != msg::kNobody) {
        const uintptr_t car = vehicles::find(o.vehicle);
        const int32_t car_handle = car ? car::handle_of(car) : -1;
        if (car_handle < 0) return false;
        native::Command(0x0681).i(o.handle).i(car_handle).f(o.offset.x).f(o.offset.y).f(o.offset.z)
            .f(o.offset_rot.x).f(o.offset_rot.y).f(o.offset_rot.z).run();  // attach_object_to_car
        return true;
    }
    if (o.player != msg::kNobody) {
        const int32_t ped = g_player_handle ? g_player_handle(o.player) : -1;
        if (ped < 0) return false;
        native::Command(0x069B).i(o.handle).i(ped).f(o.offset.x).f(o.offset.y).f(o.offset.z)
            .f(o.offset_rot.x).f(o.offset_rot.y).f(o.offset_rot.z).run();  // attach_object_to_char
        return true;
    }
    return true;
}

// An object further away than it is seen from in SA goes out of sight, and from then on by itself. What a server's
// streaming makes near the player never comes to that.
bool limit_sight(Object& o, uintptr_t actor, const Vec3& eye) {
    if (o.own || o.original) return false;  // SA-MP's mesh on it has its limit
    float distance = o.distance;
    if (!(distance > 0) && o.model > 0 && o.model < 20000) {
        const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(o.model) * 8);
        distance = info ? mem::field<float>(info, off::kModelDistance) : 0;
    }
    const float reach = sight::object(distance, o.pos.z);
    const float dx = o.pos.x - eye.x, dy = o.pos.y - eye.y, dz = o.pos.z - eye.z;
    if (!(reach > 0) || dx * dx + dy * dy + dz * dz < reach * reach || ue::same(o.limited, actor)) return false;
    materials::seen_up_to(actor, reach * 100);
    o.limited = ue::ref_to(actor);
    return true;
}

// For the log: how long a lot of objects took to get their materials, unseen until then.
void tell_haste(bool haste, int dressed, ULONGLONG now) {
    static ULONGLONG since = 0;
    static int count = 0, told = 0;
    if (haste) {
        if (!since) since = now, count = 0;
        count += dressed;
        return;
    }
    if (since && count >= 10 && told++ < 60)
        SLOG("objects: %d got their materials in %llu ms, unseen until then", count, static_cast<unsigned long long>(now - since));
    since = 0;
}

}  // namespace

void reset() { g_reset = true; }

void set_player_handles(PlayerHandle fn) { g_player_handle = fn; }

void pictured(uintptr_t object, uintptr_t actor) {
    if (GetCurrentThreadId() != g_thread) return;
    const int32_t handle = pool::handle_of(mem::at<pool::Pool*>(off::kObjectPool), kObjectSize, object);
    const auto id = g_by_handle.find(handle);
    if (id == g_by_handle.end()) return;
    const auto it = g_objects.find(id->second);
    if (it != g_objects.end() && it->second.handle == handle) hide_undressed(it->second, actor);
}

bool on_rpc(uint8_t id, net::BitStream in) {
    switch (id) {
    case msg::ObjectCreate::kId: {
        msg::ObjectCreate m;
        if (!m.read(in)) return true;
        auto old = g_objects.find(m.id);
        if (old != g_objects.end()) drop(old->second);
        Object o;
        o.model = m.model;
        o.pos = vec(m.pos);
        o.rot = vec(m.rot);
        o.distance = m.distance;
        o.no_camera = m.no_camera_collision != 0;
        o.vehicle = m.vehicle;
        o.base = m.object;
        o.offset = vec(m.offset);
        o.offset_rot = vec(m.offset_rot);
        for (const msg::ObjectMaterial& t : m.material_list) o.materials[t.index] = t;
        g_objects[m.id] = o;
        return true;
    }
    case msg::ObjectMaterialSet::kId: {
        msg::ObjectMaterialSet m;
        if (!m.read(in)) return true;
        auto it = g_objects.find(m.object);
        if (it != g_objects.end()) {
            if (it->second.model == 2714 && m.material.type == 2) {
                DLOG("objects: sign %u material %u font '%s' colour %08X back %08X text '%s'",
                     m.object, m.material.index, m.material.font.c_str(), m.material.font_colour,
                     m.material.back_colour, m.material.text.substr(0, 160).c_str());
            }
            it->second.materials[m.material.index] = m.material;
            it->second.redress = true;
        }
        return true;
    }
    case msg::ObjectNoCamera::kId: {
        msg::ObjectNoCamera m;
        if (!m.read(in)) return true;
        auto it = g_objects.find(m.object);
        if (it != g_objects.end()) it->second.no_camera = true;
        return true;
    }
    case msg::ObjectDestroy::kId: {
        msg::ObjectDestroy m;
        if (!m.read(in)) return true;
        auto it = g_objects.find(m.id);
        if (it != g_objects.end()) {
            drop(it->second);
            g_objects.erase(it);
        }
        return true;
    }
    case msg::ObjectPos::kId: {
        msg::ObjectPos m;
        if (!m.read(in)) return true;
        auto it = g_objects.find(m.id);
        if (it != g_objects.end()) {
            it->second.pos = vec(m.pos);
            it->second.moving = false;
            it->second.placed = false;
        }
        return true;
    }
    case msg::ObjectRot::kId: {
        msg::ObjectRot m;
        if (!m.read(in)) return true;
        auto it = g_objects.find(m.id);
        if (it != g_objects.end()) {
            it->second.rot = vec(m.rot);
            it->second.placed = false;
        }
        return true;
    }
    case msg::ObjectMove::kId: {
        msg::ObjectMove m;
        if (!m.read(in)) return true;
        auto it = g_objects.find(m.id);
        if (it != g_objects.end()) {
            Object& o = it->second;
            // As SA-MP: from where the object is here. It reads the server's idea of that and never uses it (a door
            // closes "from" where the server opened it: no way to go, and it jumped). One still on its way gets there
            // first.
            if (o.moving) {
                o.pos = o.to;
                if (o.turning) o.rot = o.rot_to;
                o.moving = false;
            }
            o.from = o.pos;
            o.to = vec(m.to);
            o.placed = false;
            o.seconds = m.speed > 0 ? length(o.from, o.to) / m.speed : 0;
            o.turning = m.rot.x > kKeepRotation && m.rot.y > kKeepRotation && m.rot.z > kKeepRotation;
            o.rot_from = o.rot;
            o.rot_to = o.turning ? vec(m.rot) : o.rot;
            o.start = precise_ms();
            o.moving = true;
        }
        return true;
    }
    case msg::ObjectStop::kId: {
        msg::ObjectStop m;
        if (!m.read(in)) return true;
        auto it = g_objects.find(m.id);
        if (it != g_objects.end() && it->second.moving) {
            step(it->second);
            it->second.moving = false;
            it->second.placed = false;
        }
        return true;
    }
    case msg::AttachObjectToPlayer::kId: {
        msg::AttachObjectToPlayer m;
        if (!m.read(in)) return true;
        auto it = g_objects.find(m.object);
        if (it != g_objects.end()) {
            Object& o = it->second;
            o.player = m.player;
            o.vehicle = msg::kNobody;
            o.base = msg::kNobody;
            o.offset = vec(m.offset);
            o.offset_rot = vec(m.rot);
            o.attached = false;
        }
        return true;
    }
    default:
        return false;
    }
}

void update(bool) {
    g_thread = GetCurrentThreadId();
    if (g_reset) {
        g_reset = false;
        for (auto& [id, o] : g_objects) drop(o);
        g_objects.clear();
    }
    for (const int32_t handle : g_dropped) native::Command(0x0108).i(handle).run();  // delete_object
    g_dropped.clear();

    const ULONGLONG now = GetTickCount64();
    int made = 0, limited = 0;
    struct Undressed {
        float away;  // squared
        int id;
        uintptr_t object, actor;
    };
    static std::vector<Undressed> undressed;
    undressed.clear();
    bool haste = false;
    const Vec3 eye = world::camera();
    // Loading a mesh or a material waits for the disk: past a few milliseconds the rest comes in the next frames.
    LARGE_INTEGER start, tick, freq;
    QueryPerformanceCounter(&start);
    QueryPerformanceFrequency(&freq);
    const auto busy = [&](long long ms) {
        QueryPerformanceCounter(&tick);
        return (tick.QuadPart - start.QuadPart) * 1000 > freq.QuadPart * ms;
    };
    for (auto& [id, o] : g_objects) {
        if (o.missing) continue;
        if (o.handle >= 0 && !object_of(o.handle)) {  // the game took it away
            if (o.own || o.original) materials::take_off(o.mesh);
            o.original = false;
            show(o);
            forget_handle(o);
        }
        if (o.handle < 0) {
            if (made >= (g_hurry ? kMadeUnseen : kMadePerFrame) || (made && busy(g_hurry ? kUnseenMs : kBusyMs))) continue;
            if (nobody_has(o.model)) {
                SLOG("objects: there is no model %d: a question mark", o.model);
                o.model = kNoSuchModel;
            }
            o.own = sampmodels::is_one(o.model);
            if (o.own) {
                const sampmodels::State state = sampmodels::prepare(o.model, o.distance);
                o.missing = state == sampmodels::State::none;
                if (state != sampmodels::State::ready) continue;
            } else {
                if (!o.asked) {
                    native::request_model(o.model);
                    o.asked = true;
                    o.asked_at = now;
                }
                if (!native::model_loaded(o.model)) {
                    if (now - o.asked_at > kGiveUpMs) {
                        native::release_model(o.model);
                        o.asked = false;
                        if (sampmodels::is_one(o.model)) continue;  // known by now: the game has no mesh of it
                        o.missing = true;
                        SLOG("objects: model %d did not load", o.model);
                    }
                    continue;
                }
            }
            native::Command make(0x0107);  // create_object
            make.i(o.own ? sampmodels::game_model(o.model) : o.model).f(o.pos.x).f(o.pos.y).f(o.pos.z).out();
            o.missing = true;  // should the game fail in there, this one is not tried again
            make.run();
            o.missing = false;
            o.handle = make.out_int();
            if (!o.own) native::release_model(o.model);  // the object holds it
            o.asked = false;
            ++made;
            if (o.handle < 0) {
                o.missing = true;
                SLOG("objects: the game made no object of model %d (pool full?)", o.model);
                continue;
            }
            g_by_handle[o.handle] = id;
            o.placed = false;
            o.attached = false;
            o.dressed = {};
            o.original = false;
            o.mesh = {};
            if (o.own) {
                o.carrier = sampmodels::carrier();
                o.mesh = {};
                if (!sampmodels::solid(o.model)) native::Command(0x0382).i(o.handle).i(0).run();  // set_object_collision
            }
            if (const uintptr_t actor = actor_of(object_of(o.handle))) hide_undressed(o, actor);
        }
        const bool on_something = o.vehicle != msg::kNobody || o.player != msg::kNobody || o.base != msg::kNobody;
        if (!on_something) {  // in its place first: how it lies says where its texts go
            if (o.moving) {
                o.moving = step(o);
                o.placed = false;
            }
            if (!o.placed) {
                const uintptr_t object = object_of(o.handle);
                if (object) put(o, object);
                o.placed = true;
            }
        }
        const uintptr_t object = object_of(o.handle);
        const uintptr_t actor = actor_of(object);
        if (actor && (o.redress || !ue::same(o.dressed, actor))) {
            const Vec3 at = ped::position(object);
            const float dx = at.x - eye.x, dy = at.y - eye.y, dz = at.z - eye.z, away = dx * dx + dy * dy + dz * dz;
            undressed.push_back({away, id, object, actor});
            haste |= o.unseen.object && away < kNearCamera * kNearCamera;
        }
        if (o.unseen.object && !o.own && now - o.unseen_at > kUnseenAtMostMs) show(o);
        if (actor && !on_something && limited < kLimitedPerFrame) limited += limit_sight(o, actor, eye);
        if (on_something && !o.attached) o.attached = attach(o);
    }

    // The nearest first.
    std::sort(undressed.begin(), undressed.end(), [](const Undressed& a, const Undressed& b) { return a.away < b.away; });
    int dressed = 0, tried = 0;
    for (const Undressed& u : undressed) {
        if (dressed >= (g_hurry ? kDressedUnseen : haste ? kDressedInHaste : kDressedPerFrame) || tried >= (g_hurry ? kTriedUnseen : kTriedPerFrame)) break;
        if (tried++ && busy(g_hurry ? 2 * kUnseenMs : haste ? kHasteMs : kBusyMs)) break;
        dress(u.id, g_objects[u.id], u.object, u.actor, dressed);
    }
    tell_haste(haste, dressed, now);
}

bool place(int id, Place& out) {
    const auto it = g_objects.find(id);
    if (it == g_objects.end()) return false;
    out.position = it->second.pos;
    return true;
}

bool stands(int id, Place& out) {
    const uintptr_t object = find(id), matrix = object ? mem::field<uintptr_t>(object, off::kEntityMatrix) : 0;
    if (!matrix) return false;
    out.basis = {mem::field<Vec3>(matrix, 0), mem::field<Vec3>(matrix, 0x10), mem::field<Vec3>(matrix, 0x20)};
    out.position = mem::field<Vec3>(matrix, 0x30);
    return true;
}

bool turned(int id, Vec3& at, Vec3& degrees) {
    const auto it = g_objects.find(id);
    if (it == g_objects.end()) return false;
    at = it->second.pos;
    degrees = it->second.rot;
    return true;
}

void edit(int id, const Vec3& at, const Vec3& degrees) {
    const auto it = g_objects.find(id);
    if (it == g_objects.end()) return;
    Object& o = it->second;
    o.pos = at;
    o.rot = degrees;
    o.moving = o.placed = false;
    // Also in the world at once: the handles go with it.
    if (const uintptr_t object = o.handle >= 0 && !o.attached ? object_of(o.handle) : 0) {
        put(o, object);
        o.placed = true;
    }
}

int model_of(int id) {
    const auto it = g_objects.find(id);
    return it == g_objects.end() ? -1 : it->second.model;
}

void hurry(bool on) { g_hurry = on; }

int made() {
    int n = 0;
    for (const auto& [id, o] : g_objects) n += o.handle >= 0;
    return n;
}

void standing(std::vector<Standing>& out) {
    out.clear();
    for (const auto& [id, o] : g_objects) {
        if (o.handle < 0 || o.moving || !o.placed || o.vehicle != msg::kNobody || o.player != msg::kNobody || o.base != msg::kNobody)
            continue;
        if (const uintptr_t object = object_of(o.handle)) out.push_back({id, object});
    }
}

void walls(const ped::Vec3& from, float reach, std::vector<uintptr_t>& out) {
    out.clear();
    for (const auto& [id, o] : g_objects) {
        if (o.handle < 0 || o.no_camera || o.vehicle != msg::kNobody || o.player != msg::kNobody) continue;
        const float dx = o.pos.x - from.x, dy = o.pos.y - from.y, dz = o.pos.z - from.z;
        if (dx * dx + dy * dy + dz * dz > reach * reach) continue;
        if (const uintptr_t object = object_of(o.handle)) out.push_back(object);
    }
}

uintptr_t find(int id) {
    const auto it = g_objects.find(id);
    return it != g_objects.end() && it->second.handle >= 0 ? object_of(it->second.handle) : 0;
}

bool waiting_near(const ped::Vec3& p, float radius) {
    for (const auto& [id, o] : g_objects) {
        if (o.missing || (o.handle >= 0 && !o.unseen.object) || o.vehicle != msg::kNobody || o.player != msg::kNobody) continue;
        const float dx = o.pos.x - p.x, dy = o.pos.y - p.y, dz = o.pos.z - p.z;
        if (dx * dx + dy * dy + dz * dz < radius * radius) return true;
    }
    return false;
}

int id_of(uintptr_t object) {
    const auto id = g_by_handle.find(pool::handle_of(mem::at<pool::Pool*>(off::kObjectPool), kObjectSize, object));
    return id == g_by_handle.end() ? -1 : id->second;
}

bool goes(int id) {  // samp.dll 0xa2e60
    const auto it = g_objects.find(id);
    if (it == g_objects.end()) return false;
    const Object& o = it->second;
    if (o.base != msg::kNobody) {
        const auto base = g_objects.find(o.base);
        return base != g_objects.end() && base->second.moving;
    }
    return o.vehicle != msg::kNobody || o.moving;
}

}  // namespace sampde::objects
