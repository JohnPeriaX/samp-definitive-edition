#include "game/sampmodels.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/pakindex.h"
#include "game/pictures.h"
#include "hooks.h"
#include "log.h"

namespace sampde::sampmodels {
namespace {

using mem::at;
using mem::field;

constexpr int kMostModels = 20000;
constexpr int kFirstObject = 615;                    // below: peds, weapons, vehicles, cutscene things
constexpr int kUpgradesFrom = 1000, kUpgradesTo = 1193;  // parts of vehicles: this game shows them its own way
constexpr int kSlotsFrom = 15000, kSlotsTo = 18630;      // gaps of SA's numbers, where SA-MP adds nothing
constexpr int kCarriers[] = {16101, 8661, 1575};
constexpr ULONGLONG kGiveUpMs = 8000;  // a carrier that does not load in this time

struct Collision {  // CColModel
    float min[3] = {1, 1, 1}, max[3] = {-1, -1, -1};
    float centre[3] = {}, radius = 0;
    uint8_t slot = 0;   // of the game's collision files: the first one always stays
    uint8_t flags = 0;  // 1: has shapes
    uint8_t unused[6] = {};
    uintptr_t data = 0;
};
static_assert(sizeof(Collision) == 0x38);
constexpr uint8_t kHasShapes = 1;

struct Added {
    alignas(16) uint8_t info[0x100] = {};  // the model info, with room to spare
    Collision collision;
    int carrier = -1;
    float distance = 0;
    int slot = -1;  // the number the game knows it by
};
std::map<int, std::unique_ptr<Added>> g_added;  // for as long as the game runs: objects point at them
std::set<int> g_refused;
std::map<int, bool> g_lacking;  // of the game's own models: it has no mesh of it
int g_next_slot = kSlotsFrom;
int g_carrier = 0;  // of kCarriers

uintptr_t& info_of(int model) { return at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8); }

std::string name_in(uintptr_t info) {
    const char* name = reinterpret_cast<const char*>(info + off::kModelName);
    return std::string(name, strnlen(name, off::kModelRefs - off::kModelName));
}

// The game knows the number, but has no mesh of it: what the original shows is used.
bool lacking(int model) {
    if (model < kFirstObject || model >= kMostModels || (model >= kUpgradesFrom && model <= kUpgradesTo)) return false;
    const auto known = g_lacking.find(model);
    if (known != g_lacking.end()) return known->second;
    const uintptr_t info = info_of(model);
    if (!info || !pakindex::ready()) return false;  // asked again later
    const std::string name = name_in(info);
    const bool lacks = !name.empty() && !pakindex::has_mesh(name);
    g_lacking[model] = lacks;
    if (lacks) SLOG("models: this game has no mesh of %d (%s): the original's is used", model, name.c_str());
    return lacks;
}

// A number for one of them: no model of this game's, none of the original's or SA-MP's.
int free_slot() {
    if (!pictures::settled()) return -1;
    while (g_next_slot <= kSlotsTo && (info_of(g_next_slot) || pictures::known_model(g_next_slot))) ++g_next_slot;
    return g_next_slot <= kSlotsTo ? g_next_slot++ : -1;
}

uintptr_t streaming_of(int model) {
    return mem::g_base + off::kStreamingInfos + static_cast<uintptr_t>(model) * off::kStreamingInfoSize;
}

State carrier_state() {
    static int asked = -1;
    static ULONGLONG asked_at = 0;
    static bool loaded = false;
    const int model = kCarriers[g_carrier];
    const ULONGLONG now = GetTickCount64();
    if (asked != model) {
        native::request_model(model);
        asked = model;
        asked_at = now;
        loaded = false;
    }
    if (loaded) return State::ready;
    if (native::model_loaded(model)) {
        loaded = true;
        field<uint8_t>(streaming_of(model), off::kStreamingFlags) |= off::kStreamingGameNeeds;  // it stays
        return State::ready;
    }
    if (now - asked_at < kGiveUpMs || next_carrier(model)) return State::waiting;
    return State::none;
}

// Every object with shapes is counted in the slot of its collision: that has to be there.
bool common_slot_there() {
    const uintptr_t pool = at<uintptr_t>(off::kCollisionSlots);
    const uintptr_t flags = pool ? field<uintptr_t>(pool, 8) : 0;
    return flags && !(field<uint8_t>(flags, 0) & 0x80);
}

using ReadFn = void(__fastcall*)(uint8_t* data, int32_t size, Collision* out, const char* name);

ReadFn reader() {
    static const bool there = hooks::check("the reader of collisions", &at<uint8_t>(off::kFnReadCollision), off::kSigReadCollision);
    return there ? mem::fn<ReadFn>(off::kFnReadCollision) : nullptr;
}

bool guarded_read(ReadFn read, uint8_t* data, int32_t size, Collision* out) {
    __try {
        read(data, size, out, nullptr);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool read_shape(const std::vector<uint8_t>& entry, Collision& out) {
    const ReadFn read = reader();
    if (!read || entry.size() < 0x78 || !common_slot_there()) return false;
    std::vector<uint8_t> copy = entry;  // the game writes into it
    copy.resize(copy.size() + 16);      // and reads whole vectors
    Collision made;
    if (!guarded_read(read, copy.data() + 0x20, static_cast<int32_t>(entry.size()) - 0x20, &made)) return false;
    made.slot = 0;
    out = made;
    return true;
}

bool add(int model, int carrier, const runmesh::Mesh& mesh, float distance) {
    const uintptr_t from = info_of(carrier);
    if (!from) return false;
    const auto it = g_added.find(model);
    Added* a = it == g_added.end() ? nullptr : it->second.get();
    if (!a) {
        // Every kind of model hands out its collision with the same function: if not, these are not the classes.
        const uintptr_t plain = mem::g_base + off::kPlainModelVtable;
        if (field<uintptr_t>(plain, off::kVtModelCollision) != field<uintptr_t>(field<uintptr_t>(from, 0), off::kVtModelCollision))
            return false;
        int slot = model;
        if (info_of(model)) {  // the game's own number, with nothing to show: it gets another one
            slot = lacking(model) ? free_slot() : -1;
            if (slot < 0) return false;
        }
        auto made = std::make_unique<Added>();
        a = made.get();
        const uintptr_t info = reinterpret_cast<uintptr_t>(a->info);
        memcpy(a->info, reinterpret_cast<const void*>(from), off::kPlainModelSize);
        field<uintptr_t>(info, 0) = plain;
        char name[off::kModelRefs - off::kModelName] = {};
        snprintf(name, sizeof(name), "samp%d", model);
        memcpy(a->info + off::kModelName, name, sizeof(name));
        field<uint32_t>(info, off::kModelKey) = mem::fn<uint32_t(__fastcall*)(const char*)>(off::kFnUppercaseKey)(name);
        field<int16_t>(info, off::kModelRefs) = 0;
        field<uint8_t>(info, off::kModelAlpha) = 255;
        field<uint8_t>(info, off::kModelEffects) = 0;  // the carrier's lights are not this one's
        field<int16_t>(info, off::kModelEffectsFirst) = -1;
        memset(a->info + off::kModelEffectsList, 0, 0x10);
        field<int16_t>(info, off::kModelObjectInfo) = -1;
        field<uint16_t>(info, off::kModelFlags) = off::kModelCulled;
        if (mesh.collision.empty() || !read_shape(mesh.collision, a->collision)) {
            SLOG("models: %d (%s) has no collision that can be read", model, mesh.name.c_str());
            Collision& c = a->collision;  // nothing to hit, but the game wants to know how big it is
            for (int i = 0; i < 3; ++i) {
                c.centre[i] = mesh.centre[i];
                c.min[i] = mesh.centre[i] - mesh.radius;
                c.max[i] = mesh.centre[i] + mesh.radius;
            }
            c.radius = mesh.radius;
        }
        field<uintptr_t>(info, off::kModelCollision) = reinterpret_cast<uintptr_t>(&a->collision);
        // For the streaming it is a model that is loaded and stays.
        const uintptr_t stream = streaming_of(slot);
        field<uint32_t>(stream, off::kStreamingLinks) = 0xFFFFFFFF;  // in no list
        field<uint8_t>(stream, off::kStreamingFlags) |= off::kStreamingGameNeeds;
        field<uint8_t>(stream, off::kStreamingState) = off::kStreamingLoaded;
        a->slot = slot;
        g_added[model] = std::move(made);
        info_of(slot) = info;
        if (slot != model) SLOG("models: %d (%s) is model %d for the game", model, mesh.name.c_str(), slot);
    }
    const uintptr_t info = reinterpret_cast<uintptr_t>(a->info);
    if (a->carrier != carrier) {
        a->carrier = carrier;
        field<uintptr_t>(info, off::kModelPicture) = field<uintptr_t>(from, off::kModelPicture);
        field<uintptr_t>(info, off::kModelAssets) = field<uintptr_t>(from, off::kModelAssets);
    }
    a->distance = std::max(a->distance, distance);
    if (a->distance > 0) field<float>(info, off::kModelDistance) = a->distance;
    return true;
}

}  // namespace

bool is_one(int model) {
    return g_added.count(model) || model < 0 || model >= kMostModels || !info_of(model) || lacking(model);
}

std::string model_name(int model) {
    if (model < 0 || model >= kMostModels || g_added.count(model)) return {};
    const uintptr_t info = info_of(model);
    return info ? name_in(info) : std::string();
}

int game_model(int model) {
    const auto it = g_added.find(model);
    return it == g_added.end() ? model : it->second->slot;
}

bool solid(int model) {
    const auto it = g_added.find(model);
    return it != g_added.end() && (it->second->collision.flags & kHasShapes) && it->second->collision.data;
}

State prepare(int model, float distance) {
    if (model < 0 || model >= kMostModels || g_refused.count(model)) return State::none;
    std::shared_ptr<const runmesh::Mesh> mesh;
    const pictures::State state = pictures::mesh(model, mesh);
    if (state == pictures::State::waiting) return State::waiting;
    if (state == pictures::State::none) {
        g_refused.insert(model);
        if (g_refused.size() < 200) SLOG("models: %d has no mesh in this game nor in the original's files", model);
        return State::none;
    }
    const State carries = carrier_state();
    if (carries != State::ready) return carries;
    if (add(model, carrier(), *mesh, distance > 0 ? distance : mesh->distance)) return State::ready;
    g_refused.insert(model);
    SLOG("models: the game does not take %d", model);
    return State::none;
}

int carrier() { return kCarriers[g_carrier]; }

bool next_carrier(int failed) {
    if (failed != carrier()) return true;  // somebody was here before
    if (g_carrier + 1 >= static_cast<int>(std::size(kCarriers))) return false;
    ++g_carrier;
    SLOG("models: model %d carries no meshes, now model %d", failed, carrier());
    return true;
}

}  // namespace sampde::sampmodels
