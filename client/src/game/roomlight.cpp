#include "game/roomlight.h"

#include <windows.h>

#include <cmath>
#include <string>

#include "game/memory.h"
#include "game/objects.h"
#include "game/offsets.h"
#include "game/ped.h"
#include "game/roomsky.h"
#include "game/ue.h"
#include "game/world.h"
#include "hooks.h"
#include "log.h"

namespace sampde::roomlight {
namespace {

using mem::field;
using ped::Vec3;

// This game's rooms are seen with the eye of its dark ones, 2^kEye of what is there, and everything in them that shines
// by itself (bulbs, screens, signs) was made for that. The lights are as much stronger, so that a texture is on the
// screen about as bright as it is: what faces up gets kAround + kAbove, a wall kAround and some of kAbove, a ceiling
// kAround.
constexpr float kEye = -1.83f, kStronger = 3.555f;  // 2^-kEye
constexpr float kAround = 0.55f * kStronger;
constexpr float kAbove = 1.05f * kStronger;  // over pi, as Unreal counts a sun
constexpr float kAboveShine = 0.3f;
// The same on top of the light a room of the game's has. The eye there takes 2^-0.5 of what there is.
constexpr float kGamesStronger = 1.414f;
constexpr float kGamesAround = 0.2f * kGamesStronger, kGamesAbove = 0.3f * kGamesStronger;

// The engine's own plain cube map, the average of its colours, and what makes them grey.
constexpr char kCube[] = "/Engine/EngineResources/DefaultTextureCube.DefaultTextureCube";
constexpr float kCubeLight = 0.202f;
struct Colour {
    float r, g, b, a;
};
constexpr Colour kCubeToGrey = {0.202f / 0.235f, 0.202f / 0.273f, 0.94f, 1.0f};  // a little warm
constexpr float kLevelsCubeLight = 0.067f;  // of the level's own one, when the engine's cannot be had

template <typename T>
void set(uintptr_t object, const char* function, T value) {
    ue::call(object, function, &value, sizeof(value));
}

struct {
    ue::Ref around, above, volume;
    float cube = kCubeLight;
    bool some = false;  // only some of it, in a room of the game's
} g_light;

void light_around(uintptr_t light) {
    field<uint8_t>(light, off::kSkyLightUniform) = 1;  // as the outside's has it
    set<uint8_t>(light, "SetMobility", 2);             // movable: the kind this game draws
    set<uint8_t>(light, "SetCastShadows", 0);
    const uintptr_t cube = ue::load_object(kCube);
    if (cube) {
        set(light, "SetCubemap", cube);
        set(light, "SetLightColor", kCubeToGrey);
    }
    g_light.cube = cube ? kCubeLight : kLevelsCubeLight;
    g_light.around = ue::ref_to(light);
}

void light_above(uintptr_t light) {
    set<uint8_t>(light, "SetCastShadows", 0);  // the room's roof lets it through
    set(light, "SetSpecularScale", kAboveShine);
    g_light.above = ue::ref_to(light);
}

// The eye stays as it is, whatever is looked at.
void expose(uintptr_t volume) {
    const uintptr_t s = volume + off::kVolumeSettings;
    field<float>(s, off::kExposureBias) = kEye;
    field<float>(s, off::kExposureMin) = field<float>(s, off::kExposureMax) = 1.0f;
    g_light.volume = ue::ref_to(volume);
}

// How much of it there is. A room of the game's keeps its own eye, and has no sky behind its walls.
void measure_out() {
    const bool some = g_light.some;
    if (ue::there(g_light.around)) set(g_light.around.object, "SetIntensity", (some ? kGamesAround : kAround) / g_light.cube);
    if (ue::there(g_light.above)) set(g_light.above.object, "SetIntensity", some ? kGamesAbove : kAbove);
    if (!ue::there(g_light.volume)) return;
    field<float>(g_light.volume.object, off::kVolumeWeight) = some ? 0.0f : 1.0f;
    roomsky::hang(some ? 0 : g_light.volume.object);
}

// The rooms of this game have a haze in them, thick in clubs, garages and casinos. SA's have none, and one of them on a
// server is as wide as a street: its far end was grey (2026-12-23). The fog of the open air is another class.
// They also have a sky light each, of use only while their light was baked. The engine draws with the sky light that
// came last, and that has to be the one of InteriorLighting.
void clear_out(uintptr_t level, const std::string& map) {
    const auto* actors = field<const uintptr_t*>(level, off::kLevelActors);
    const int32_t count = field<int32_t>(level, off::kLevelActors + 8);
    for (int32_t i = 0; actors && i < count; ++i) {
        const uintptr_t cls = actors[i] ? ue::class_of(actors[i]) : 0;
        if (!cls) continue;
        const std::string& kind = ue::name_of(cls);
        if (map == "int_gen_lahotel" && ue::name_of(actors[i]) == "SM_frame_clip") {
            float at[3] = {};
            if (ue::actor_position(actors[i], at) && std::fabs(at[0] - 1729.90f) < 0.5f &&
                std::fabs(at[1] + 1670.20f) < 0.5f && std::fabs(at[2] - 23.84f) < 0.5f) {
                set<uint8_t>(actors[i], "SetActorHiddenInGame", 1);
                SLOG("roomlight: hid the extra picture at the hotel stairs");
            }
        }
        const bool haze = kind.rfind("BP_HeightFog_", 0) == 0;
        const bool baked = kind.rfind("BP_InteriorFillLight", 0) == 0 || (kind == "SkyLight" && map.rfind("int_", 0) == 0);
        if (!haze && !baked) continue;
        const uintptr_t part = field<uintptr_t>(actors[i], haze ? off::kFogOfActor : off::kLightOfActor);
        if (!part) continue;
        uint8_t unseen[2] = {0, 0};  // not visible, its children as they are
        ue::call(part, "SetVisibility", &unseen, sizeof(unseen));
        SLOG("roomlight: no %s in %s", haze ? "haze" : "sky light", map.c_str());
    }
}

// --- under the open sky

constexpr int kRays = 21;            // 5 straight up round the player, 8 at 20 degrees, 8 at 45
constexpr int kRaysPerFrame = 4;
constexpr int kLowRaysClear = 12;    // of the 16
constexpr int kRoundsInARow = 2;
constexpr ULONGLONG kRoundMs = 400;  // from one round to the next
constexpr float kFar = 80.0f;        // metres
constexpr float kChest = 0.4f;       // above the middle of the player
constexpr float kFloor = 3.0f;       // it stands on something this near: the room is there
constexpr float kObjectsAround = 40.0f;

bool g_known = false;  // the game's two functions that show a level are the ones we know

struct {
    int visit = 0;
    bool open = false;  // the sky is over it
    int ray = 0, up = 0, low = 0, rounds = 0;
    Vec3 from;
    ULONGLONG next = 0;
} g_room;

Vec3 end_of(int ray, const Vec3& p) {
    if (ray < 5) {
        constexpr float x[5] = {0, 0.8f, -0.8f, 0, 0}, y[5] = {0, 0, 0, 0.8f, -0.8f};
        return {p.x + x[ray], p.y + y[ray], p.z + kFar};
    }
    const float turn = static_cast<float>((ray - 5) % 8) * 0.785398f, rise = ray < 13 ? 0.349066f : 0.785398f;
    return {p.x + kFar * std::cos(rise) * std::cos(turn), p.y + kFar * std::cos(rise) * std::sin(turn), p.z + kFar * std::sin(rise)};
}

uintptr_t streaming(uintptr_t map, const char* level_name) {
    ue::Name name;
    if (!g_known || !map || !ue::make_name(level_name, name)) return 0;
    const uint64_t packed = static_cast<uint32_t>(name.index) | static_cast<uint64_t>(static_cast<uint32_t>(name.number)) << 32;
    return mem::fn<uintptr_t(__fastcall*)(uintptr_t, uint64_t)>(off::kFnStreamingLevel)(field<uintptr_t>(map, off::kWorldMapSettings), packed);
}

void show(uintptr_t map, const char* level_name, bool on) {
    const uintptr_t level = streaming(map, level_name);
    if (level) mem::fn<void(__fastcall*)(uintptr_t, bool)>(off::kFnShowLevel)(level, on);
}

void open(uintptr_t map, bool on) {
    if (g_room.open == on) return;
    g_room.open = on;
    show(map, "NewSkyLighting", on);
    show(map, "InteriorLighting", !on);
    SLOG("roomlight: the sky is %s the server's interior", on ? "over" : "not over");
}

}  // namespace

void install() {
    g_known = hooks::check("GetStreamingLevel", &mem::at<uint8_t>(off::kFnStreamingLevel), off::kSigStreamingLevel) &&
              hooks::check("SetShouldBeVisible", &mem::at<uint8_t>(off::kFnShowLevel), off::kSigShowLevel);
}

bool there(uintptr_t map) {
    if (g_room.open || !ue::ready()) return true;
    const uintptr_t light = streaming(map, "InteriorLighting"), level = light ? field<uintptr_t>(light, off::kStreamingLevel) : 0;
    return !light || (level && (field<uint8_t>(level, off::kLevelFlags) & off::kLevelVisible));
}

void shown(uintptr_t level) {
    if (!ue::ready() || !level) return;
    const uintptr_t world = ue::outer_of(level);
    if (!world) return;
    const std::string& map = ue::name_of(world);
    if (map != "InteriorLighting") {
        clear_out(level, map);
        return;
    }
    const auto* actors = field<const uintptr_t*>(level, off::kLevelActors);
    const int32_t count = field<int32_t>(level, off::kLevelActors + 8);
    int done = 0;
    for (int32_t i = 0; actors && i < count; ++i) {
        const uintptr_t actor = actors[i];
        if (!actor) continue;
        const std::string& kind = ue::name_of(ue::class_of(actor));
        if (kind == "PostProcessVolume") {
            expose(actor);
        } else if (kind == "SkyLight" || kind == "DirectionalLight") {
            const uintptr_t light = field<uintptr_t>(actor, off::kLightOfActor);
            if (!light) continue;
            if (kind == "SkyLight") light_around(light);
            else light_above(light);
        } else {
            continue;
        }
        ++done;
    }
    measure_out();
    SLOG("roomlight: the light for rooms is set, %d of 3%s", done, g_light.some ? ", some of it" : "");
}

void update(int visit, bool lit, uintptr_t map) {
    if (g_light.some != lit) {
        g_light.some = lit;
        if (ue::ready()) measure_out();
    }
    if (!visit) {
        // Out again the game shows the sky itself. In a room of its own it does not know that the sky is still there.
        if (g_room.open && mem::at<int32_t>(off::kCurrentArea) != 0) show(map, "NewSkyLighting", false);
        g_room = {};
        return;
    }
    const ULONGLONG now = GetTickCount64();
    if (visit != g_room.visit) {
        open(map, false);
        g_room = {};
        g_room.visit = visit;
        g_room.next = now + kRoundMs;
    }
    const uintptr_t me = ped::local();
    if (g_room.open || !me || now < g_room.next) return;
    if (g_room.ray == 0) {
        g_room.from = ped::position(me);
        const Vec3 below = {g_room.from.x, g_room.from.y, g_room.from.z - kFloor};
        if (objects::waiting_near(g_room.from, kObjectsAround) || world::in_sight(g_room.from, below)) {
            g_room.next = now + kRoundMs;
            return;
        }
        g_room.from.z += kChest;
        g_room.up = g_room.low = 0;
    }
    for (int i = 0; i < kRaysPerFrame && g_room.ray < kRays; ++i, ++g_room.ray) {
        Vec3 from = g_room.from;
        const Vec3 to = end_of(g_room.ray, from);
        if (g_room.ray < 5) from.x = to.x, from.y = to.y;
        if (world::in_sight(from, to)) ++(g_room.ray < 5 ? g_room.up : g_room.low);
    }
    if (g_room.ray < kRays) return;
    g_room.ray = 0;
    g_room.next = now + kRoundMs;
    g_room.rounds = g_room.up == 5 && g_room.low >= kLowRaysClear ? g_room.rounds + 1 : 0;
    if (g_room.rounds >= kRoundsInARow) open(map, true);
}

}  // namespace sampde::roomlight
