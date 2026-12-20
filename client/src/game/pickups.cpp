#include "game/pickups.h"

#include <windows.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <vector>

#include "game/gamefiles.h"
#include "game/materials.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "hooks.h"
#include "game/sampmodels.h"
#include "game/ue.h"
#include "log.h"
#include "net/messages.h"

namespace sampde::pickups {
namespace {

namespace msg = net::msg;

constexpr int kMadePerFrame = 20;
// samp.dll runs its pickup pool (0x10010070) when a frame counter is past 5, then counts again from 0: every 7th
// frame. A pickup it told the server of waits 15 of those runs before it tells again (0x1000ff90).
constexpr int kFramesPerRun = 7;
constexpr int kRunsBetween = 15;
constexpr ULONGLONG kGiveUpMs = 8000;

struct Pickup {
    int model = 0, type = 0;
    msg::Vec pos;
    int32_t handle = -1;
    bool asked = false, missing = false;
    ULONGLONG asked_at = 0;
    bool own = false;       // a model of SA-MP's own
    int timer = 0;          // runs of the pool before it is told of again
    int carrier = -1;       // what it was made with, see sampmodels
    ue::Ref dressed;        // the actor its mesh hangs on
    int dress_tries = 0;
    materials::Own mesh;
};

std::map<int, Pickup> g_pickups;  // by the server's id
int g_frames = 0;
std::vector<int32_t> g_dropped;
bool g_reset = false;

void drop(Pickup& p) {
    if (p.own) materials::take_off(p.mesh);
    if (p.handle >= 0) g_dropped.push_back(p.handle);
    p.handle = -1;
}

// The object the game shows for it, 0 while the player is far away.
uintptr_t game_pickup(int32_t handle);

uintptr_t object_of(int32_t handle) {
    const uintptr_t pickup = game_pickup(handle);
    return pickup ? mem::field<uintptr_t>(pickup, off::kPickupObject) : 0;
}

uintptr_t game_pickup(int32_t handle) {
    const int index = handle & 0xFFFF;
    if (handle < 0 || index >= off::kPickupCount) return 0;
    const uintptr_t pickup = mem::g_base + off::kPickups + static_cast<uintptr_t>(index) * off::kPickupSize;
    if (!mem::field<uint8_t>(pickup, off::kPickupType) || mem::field<uint16_t>(pickup, off::kPickupReference) != handle >> 16) return 0;
    return pickup;
}

bool invisible(uintptr_t pickup) {
    using Fn = bool (*)(uintptr_t);
    static const bool ok = hooks::check("CPickup::PickUpShouldBeInvisible",
                                        reinterpret_cast<void*>(mem::g_base + off::kFnPickupInvisible), off::kSigPickupInvisible);
    return ok && reinterpret_cast<Fn>(mem::g_base + off::kFnPickupInvisible)(pickup);
}

// Whether the player touches it now, as the game's CPickup::Update (0x10a6110 here, 0x457410 in SA) decides before
// it does anything with the touch: samp.dll hooks in right there (0x4579c6) and tells the server, whatever the type
// does then, also of the types the game does nothing for (1, 23 and up), which it never counts as picked up.
bool touched(uintptr_t pickup, uintptr_t player) {
    const uint8_t flags = mem::field<uint8_t>(pickup, off::kPickupFlags);
    if ((flags & 1) || !(flags & 8)) return false;  // gone for now, or far: not updated
    const uint8_t type = mem::field<uint8_t>(pickup, off::kPickupType);
    if (type >= 9 && type <= 14) return false;  // mines and packages: a way of their own, without the hook
    const uintptr_t object = mem::field<uintptr_t>(pickup, off::kPickupObject);
    if (!object || !player) return false;
    const int model = mem::field<int16_t>(object, off::kEntityModel);
    const auto mi = [](uintptr_t at) { return static_cast<int>(mem::field<uint16_t>(mem::g_base, at)); };
    const bool in_car = ped::in_vehicle(player);
    if (model == mi(off::kModelBribe)) {
        if (in_car) return false;  // the game asks whether the car touches a sphere of 2 m: not done here
    } else {
        if (model == mi(off::kModelCameraPickup)) return false;
        for (const uintptr_t at : off::kModelsForMissions)
            if (model == mi(at) && ped::dying(player)) return false;
        if (in_car || ped::dying(player)) return false;
    }
    const ped::Vec3 me = ped::position(player);
    const float x = mem::field<int16_t>(pickup, off::kPickupPosition) * 0.125f;
    const float y = mem::field<int16_t>(pickup, off::kPickupPosition + 2) * 0.125f;
    const float z = mem::field<int16_t>(pickup, off::kPickupPosition + 4) * 0.125f;
    if (!(std::fabs(me.z - z) < 2.0f)) return false;
    if (!((me.x - x) * (me.x - x) + (me.y - y) * (me.y - y) < 1.8f)) return false;
    return !invisible(pickup);
}

// This game draws a pickup with an actor of its own (BP_Pickup_SanAndreas, a GTAMarkerActor): the model turning, a
// glowing outline and a light on what is around it, coloured per model. They may glow; but a red light (a house of
// somebody's, 1272) makes a red patch on the ground like a marker's zone, which SA-MP never had: that one is put out,
// again and again, as the actor may light it again.
constexpr ULONGLONG kLightsEveryMs = 1000;
ULONGLONG g_lights_at = 0;
uintptr_t g_light_class = 0;

// SA's size of a pickup (CPickups::DoPickUpEffects, 0x455C07): a model smaller than 1.2 m grows by 60 % of what it
// lacks, from its collision box; the minigun is 1.2.
float sa_scale(uintptr_t object) {
    const int model = mem::field<int16_t>(object, off::kEntityModel);
    if (model == 362) return 1.2f;
    const uintptr_t info = model >= 0 && model < 20000 ? mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8) : 0;
    const uintptr_t box = info ? mem::field<uintptr_t>(info, off::kModelCollision) : 0;  // CColModel: min, max first
    if (!box) return 1.0f;
    float size = 0;
    for (uintptr_t i = 0; i < 3; ++i) size = std::max(size, mem::field<float>(box, 0x0C + i * 4) - mem::field<float>(box, i * 4));
    if (!(size > 0.01f) || size > 100.0f) return 1.0f;
    return (std::max(1.2f / size, 1.0f) - 1.0f) * 0.6f + 1.0f;
}

bool reddish(const float c[4]) { return c[0] > 0.2f && c[1] < c[0] * 0.5f && c[2] < c[0] * 0.5f; }

void put_out(uintptr_t light) {
    struct {
        bool visible, children;
    } off{false, false};
    ue::call(light, "SetVisibility", &off, sizeof(off));  // nothing happens when it is out already
    // A pulse or the game's own lights set the intensity again and again: black and no reach stay.
    float none = 0;
    ue::call(light, "SetIntensity", &none, sizeof(none));
    ue::call(light, "SetAttenuationRadius", &none, sizeof(none));
    struct {
        float r, g, b, a;
        bool srgb;
    } black{0.0f, 0.0f, 0.0f, 1.0f, true};
    static_assert(sizeof(black) == 20);
    ue::call(light, "SetLightColor", &black, sizeof(black));
}

// The pickup's object has that actor as its picture (CObject +0x20).
int put_out_red_lights(uintptr_t actor) {
    struct {
        uintptr_t cls;
        ue::Array<uintptr_t> out;
    } got{g_light_class, {}};
    static_assert(sizeof(got) == 24);
    if (!ue::call(actor, "K2_GetComponentsByClass", &got, sizeof(got))) return 0;
    static int lines = 0;
    int red = 0;
    for (int32_t k = 0; k < got.out.count && k < 16; ++k) {
        const uintptr_t light = got.out.data[k];
        float colour[4] = {};
        if (!light || !ue::call(light, "GetLightColor", colour, sizeof(colour))) continue;
        if (lines < 12 && ++lines)
            SLOG("pickups: %s has light %s, colour %.2f %.2f %.2f", ue::name_of(actor).c_str(), ue::name_of(light).c_str(),
                 colour[0], colour[1], colour[2]);
        if (!reddish(colour)) continue;
        ++red;
        static int told = 0;
        if (told < 20 && ++told)
            SLOG("pickups: red light %s (%s) of %s put out, colour %.2f %.2f %.2f", ue::name_of(light).c_str(),
                 ue::name_of(ue::class_of(light)).c_str(), ue::name_of(actor).c_str(), colour[0], colour[1], colour[2]);
        put_out(light);
    }
    gamefiles::free_memory(got.out.data);
    return red;
}

// Lights near the server's pickups that the pickup actors do not own: a red one lit a door up where SA-MP showed the
// pickup alone. A pass over Unreal's objects every few seconds, a slice of them a frame; each light seen is told once.
constexpr int32_t kScanPerFrame = 20000;
constexpr ULONGLONG kScanEveryMs = 3000;
constexpr float kScanReach = 300.0f;  // centimetres around a pickup
int32_t g_scan_at = -1;               // the next object of the pass running, -1 = none
ULONGLONG g_scan_started = 0;
uintptr_t g_light_kinds[3] = {};      // point, spot and rect light components
std::vector<std::array<float, 3>> g_scan_near;

void look_at_light(uintptr_t light) {
    float colour[4] = {};
    if (!ue::call(light, "GetLightColor", colour, sizeof(colour))) return;
    const bool red = reddish(colour);
    static std::set<uintptr_t> told;
    if (told.size() < 300 && told.insert(light).second) {
        const uintptr_t owner = ue::outer_of(light);
        SLOG("pickups: light %s (%s) of %s (%s) near a pickup, colour %.2f %.2f %.2f%s", ue::name_of(light).c_str(),
             ue::name_of(ue::class_of(light)).c_str(), owner ? ue::name_of(owner).c_str() : "-",
             owner ? ue::name_of(ue::class_of(owner)).c_str() : "-", colour[0], colour[1], colour[2],
             red ? ": red, put out" : "");
    }
    if (red) put_out(light);
}

void scan_lights(ULONGLONG now) {
    if (!g_light_class || !ue::ready()) return;
    if (g_scan_at < 0) {
        if (now - g_scan_started < kScanEveryMs) return;
        g_scan_started = now;
        if (!g_light_kinds[0]) {
            g_light_kinds[0] = ue::find_class("PointLightComponent");
            g_light_kinds[1] = ue::find_class("SpotLightComponent");
            g_light_kinds[2] = ue::find_class("RectLightComponent");
        }
        g_scan_near.clear();
        for (const auto& [id, p] : g_pickups)
            if (p.handle >= 0) g_scan_near.push_back({p.pos.x * 100.0f, -p.pos.y * 100.0f, p.pos.z * 100.0f});
        if (g_scan_near.empty()) return;
        g_scan_at = 0;
    }
    const uintptr_t chunks = mem::at<uintptr_t>(off::kUeObjects);
    const int32_t count = mem::at<int32_t>(off::kUeObjectCount);
    if (!chunks) {
        g_scan_at = -1;
        return;
    }
    const int32_t end = std::min(count, g_scan_at + kScanPerFrame);
    for (int32_t i = g_scan_at; i < end; ++i) {
        const uintptr_t chunk = reinterpret_cast<const uintptr_t*>(chunks)[i >> 16];
        if (!chunk) {
            i |= 0xffff;
            continue;
        }
        const uintptr_t item = chunk + static_cast<uintptr_t>(i & 0xffff) * off::kUeObjectItemSize;
        const uintptr_t object = mem::field<uintptr_t>(item, 0);
        if (!object || (mem::field<uint32_t>(item, off::kUeItemFlags) & off::kUeItemDying)) continue;
        const uintptr_t cls = ue::class_of(object);
        if (!cls || (cls != g_light_kinds[0] && cls != g_light_kinds[1] && cls != g_light_kinds[2])) continue;
        if (mem::field<uint32_t>(object, off::kUeObjectFlags) & off::kUeObjectNotLive) continue;
        const float* t = reinterpret_cast<const float*>(object + off::kUeComponentToWorld + off::kUeTranslation);
        for (const auto& q : g_scan_near) {
            const float dx = t[0] - q[0], dy = t[1] - q[1], dz = t[2] - q[2];
            if (dx * dx + dy * dy < kScanReach * kScanReach && std::fabs(dz) < kScanReach) {
                look_at_light(object);
                break;
            }
        }
    }
    g_scan_at = end >= count ? -1 : end;
}

// Hangs SA-MP's mesh on what the game shows, every time it shows something new.
void dress(int id, Pickup& p) {
    static const std::map<int, msg::ObjectMaterial> kNone;
    const uintptr_t object = object_of(p.handle);
    const uintptr_t actor = object ? mem::field<uintptr_t>(object, off::kEntityRwObject) : 0;
    if (!actor || ue::same(p.dressed, actor)) return;
    const materials::Result result = materials::apply_own(actor, p.model, kNone, 0, p.mesh, {}, true);
    if (result == materials::Result::waiting) return;
    if (result == materials::Result::not_ready && ++p.dress_tries <= 600) return;
    if (result != materials::Result::done) {
        SLOG("pickups: pickup %d (model %d) takes no mesh", id, p.model);
        drop(p);  // better nothing than the model that should have carried it
        p.missing = result != materials::Result::not_ready || !sampmodels::next_carrier(p.carrier);
    }
    p.dressed = ue::ref_to(actor);
    p.dress_tries = 0;
}

}  // namespace

bool on_rpc(uint8_t id, const net::BitStream& data) {
    net::BitStream in = data;
    if (id == msg::PickupCreate::kId) {
        msg::PickupCreate m;
        if (!m.read(in)) return true;
        auto old = g_pickups.find(static_cast<int>(m.id));
        if (old != g_pickups.end()) drop(old->second);
        Pickup p;
        p.model = static_cast<int>(m.model);
        p.type = static_cast<int>(m.type);
        p.pos = m.pos;
        g_pickups[static_cast<int>(m.id)] = p;
        return true;
    }
    if (id == msg::PickupDestroy::kId) {
        msg::PickupDestroy m;
        if (!m.read(in)) return true;
        auto it = g_pickups.find(static_cast<int>(m.id));
        if (it != g_pickups.end()) {
            drop(it->second);
            g_pickups.erase(it);
        }
        return true;
    }
    return false;
}

void update(net::Session& session) {
    if (g_reset) {
        g_reset = false;
        for (auto& [id, p] : g_pickups) drop(p);
        g_pickups.clear();
    }
    for (const int32_t handle : g_dropped) native::Command(0x0215).i(handle).run();  // remove_pickup
    g_dropped.clear();

    const ULONGLONG now = GetTickCount64();
    const bool lights = now - g_lights_at >= kLightsEveryMs && ue::ready();
    if (lights) {
        g_lights_at = now;
        if (!g_light_class) g_light_class = ue::find_class("LightComponent");
    }
    scan_lights(now);
    int red = 0;
    const bool run = ++g_frames >= kFramesPerRun;
    if (run) g_frames = 0;
    const uintptr_t player = ped::local();
    int made = 0;
    for (auto& [id, p] : g_pickups) {
        if (p.missing) continue;
        if (p.handle >= 0) {
            const bool taken = native::Command(0x0214).i(p.handle).run();  // has_pickup_been_collected
            if (p.type == 14) {  // picked up with a car: samp.dll asks the game in its runs, and tells every time
                if (taken) session.send_pickup(id);
            } else {
                if (run && p.timer > 0) --p.timer;
                const uintptr_t pickup = game_pickup(p.handle);
                // The game takes the ones that go away in the same update as the touch: whichever is seen first.
                if ((taken || (pickup && touched(pickup, player))) && p.timer == 0) {
                    session.send_pickup(id);
                    p.timer = kRunsBetween;
                }
            }
            if (p.own) dress(id, p);
            if (lights && g_light_class) {
                const uintptr_t object = object_of(p.handle);
                const uintptr_t actor = object ? mem::field<uintptr_t>(object, off::kEntityRwObject) : 0;
                if (actor) {
                    red += put_out_red_lights(actor);
                    materials::pickup_size(actor, sa_scale(object));
                }
            }
            static int told = 0;  // which actor draws a pickup: the object's own, or one of the pickups' kind
            if (told < 6) {
                const uintptr_t object = object_of(p.handle);
                const uintptr_t actor = object ? mem::field<uintptr_t>(object, off::kEntityRwObject) : 0;
                if (actor && ue::ready()) {
                    ++told;
                    const uintptr_t root = mem::field<uintptr_t>(actor, off::kUeRootComponent);
                    SLOG("pickups: pickup %d (model %d) is drawn by %s (%s), root %s (%s)", id, p.model, ue::name_of(actor).c_str(),
                         ue::name_of(ue::class_of(actor)).c_str(), root ? ue::name_of(root).c_str() : "none",
                         root ? ue::name_of(ue::class_of(root)).c_str() : "-");
                }
            }
            continue;
        }
        if (made >= kMadePerFrame) continue;
        p.own = sampmodels::is_one(p.model);
        if (p.own) {
            const sampmodels::State state = sampmodels::prepare(p.model, 0);
            p.missing = state == sampmodels::State::none;
            if (state != sampmodels::State::ready) continue;
            p.carrier = sampmodels::carrier();
            p.mesh = {};
            p.dressed = {};
        } else {
            if (!p.asked) {
                native::request_model(p.model);
                p.asked = true;
                p.asked_at = now;
            }
            if (!native::model_loaded(p.model)) {
                if (now - p.asked_at > kGiveUpMs) {
                    native::release_model(p.model);
                    p.asked = false;
                    if (sampmodels::is_one(p.model)) continue;  // known by now: the game has no mesh of it
                    p.missing = true;
                    SLOG("pickups: model %d did not load", p.model);
                }
                continue;
            }
        }
        native::Command make(0x0213);  // create_pickup: model, type, place
        make.i(p.own ? sampmodels::game_model(p.model) : p.model).i(p.type).f(p.pos.x).f(p.pos.y).f(p.pos.z).out();
        p.missing = true;  // should the game fail in there, this one is not tried again
        make.run();
        p.missing = false;
        p.handle = make.out_int();
        if (!p.own) native::release_model(p.model);
        ++made;
        if (p.handle < 0) {
            p.missing = true;
            SLOG("pickups: the game made no pickup of model %d", p.model);
        }
    }
    static int told_red = 0;
    if (red && told_red < 5 && ++told_red) SLOG("pickups: %d red lights of pickups put out", red);
}

void reset() { g_reset = true; }

}  // namespace sampde::pickups
