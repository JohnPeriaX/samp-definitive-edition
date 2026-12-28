#include "game/vehicleprototype.h"

#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "debuglog.h"
#include "game/col3_validation.h"
#include "game/gamefiles.h"
#include "game/handling_baseline.h"
#include "game/vehicleasset.h"
#include "game/limits.h"
#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/pool.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"

namespace sampde::vehicleprototype {
namespace {

constexpr size_t kVehicleInfoSize = 1736;
constexpr size_t kEntrySize = 160;
constexpr size_t kHandlingSize = 224;
constexpr uintptr_t kHandlingTable = 0x5649794;
constexpr uintptr_t kHandlingConvert = 0x13afaa0;
constexpr char kSigHandlingConvert[] = "48 83 EC 78 F3 0F 10 82 94 00 00 00 F3 0F 59 05 04 83 81 03 0F B6 42 20";
constexpr uintptr_t kAssetManager = 0x5725750;
constexpr uintptr_t kRegisterAssets = 0xaf68b0;
constexpr uintptr_t kUnregisterAssets = 0xaf6cd0;
constexpr uintptr_t kSetupSuspension = 0x1379da0;
constexpr uintptr_t kVehicleCollision = 0x1132900;
constexpr uintptr_t kAutomobileVtable = 0x4322b78;
constexpr uintptr_t kVehicleVtable = 0x43170a0;
constexpr uintptr_t kWrapperVtable = 0x431ae50;
constexpr uintptr_t kStructurePool = 0x523b658;
constexpr uintptr_t kCollisionTarget = 0x572b210;
constexpr uintptr_t kLoadCollision = 0x104a440;
constexpr uintptr_t kSetVehicle = 0x120dbe0;
constexpr uintptr_t kSetEntry = 0x120bd90;
constexpr uintptr_t kReleaseVehicle = 0x120e450;
constexpr uintptr_t kAllocColModel = 0x104bc60;
constexpr uintptr_t kFreeColModel = 0x11f55c0;
constexpr uint8_t kRpcDefine = 200;
constexpr int kSlotCount = kLastSlot - kFirstSlot + 1;
constexpr int kMaxOverrides = 64;

constexpr char kSigCollision[] = "48 89 5C 24 08 48 89 74 24 10 48 89 7C 24 18 55 41 54 41 55 41 56 41 57";
constexpr char kSigVehicle[] = "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 57 48 83 EC 30 4C 8B 0D";
constexpr char kSigEntry[] = "40 53 48 83 EC 20 4C 8B C2 48 8B D9 48 39 51 58 74 54";
constexpr char kSigRelease[] = "48 89 5C 24 08 57 48 83 EC 20 48 8B B9 A8 00 00 00 48 8B D9 48 85 FF";
constexpr char kSigRegisterAssets[] = "44 89 44 24 18 48 89 4C 24 08 53 56 57 41 54 41 55 41 56 48 83 EC 78 48";
constexpr char kSigUnregisterAssets[] = "40 53 48 83 EC 20 48 63 81 88 00 00 00 33 DB 85 C0 7E 73 48 89 7C 24 30";
constexpr char kSigSetupSuspension[] = "48 89 5C 24 18 55 56 57 41 54 41 55 41 56 41 57 48 8B EC 48 81 EC 80 00";
constexpr char kSigVehicleCollision[] = "40 53 48 83 EC 30 0F B6 41 6A 48 8B D9 24 07 3C 02 75 20 48 0F BE 81 F7";
constexpr char kSigAllocColModel[] = "40 53 48 83 EC 50 4C 8B 05 0B F9 6D 04 32 C9 33 DB 45 8B 58 10";
constexpr char kSigFreeColModel[] = "40 53 48 83 EC 20 48 8B D9 E8 B2 63 E5 FF 4C 8B 05 A3 5F 53 04";

struct Override {
    uint16_t offset = 0;
    uint8_t kind = 0;  // 0 float, 1 byte, 2 uint32, 3 text
    float value = 0;
    std::string text;
    uint32_t raw = 0;
};

bool valid_override(const Override& o) {
    if (o.kind > 4 || o.offset >= kHandlingSize) return false;
    const size_t width = o.kind == 1 ? 1 : o.kind == 3 ? o.text.size() : 4;
    if (!width || width > kHandlingSize - o.offset) return false;
    if (o.offset <= 118 && o.offset + width > 118 && (o.kind != 1 || o.offset != 118)) return false;
    if (o.kind == 0 && o.offset >= 172 && o.offset <= 196) {
        if (!std::isfinite(o.value)) return false;
        if (o.offset == 172 && (o.value <= 0.001f || o.value > 100.0f)) return false;
        if ((o.offset == 176 || o.offset == 180) && (o.value < 0.0f || o.value > 100.0f)) return false;
        if ((o.offset == 184 || o.offset == 188) && std::fabs(o.value) > 2.0f) return false;
        if (o.offset == 192 && (o.value < 0.0f || o.value > 1.0f)) return false;
        if (o.offset == 196 && (o.value < 0.0f || o.value > 10.0f)) return false;
    }
    if (o.kind == 3 || o.kind == 4) return true;
    if (!std::isfinite(o.value)) return false;
    if (o.kind == 1 && (o.value < 0.0f || o.value > 255.0f || std::floor(o.value) != o.value)) return false;
    if (o.kind == 2 && (o.value < 0.0f || static_cast<double>(o.value) >= 4294967296.0)) return false;
    if (o.offset == 118 && (o.value < 1.0f || o.value > 5.0f)) return false;
    return true;
}

bool raw_baseline(uintptr_t source, RawHandlingBaseline& baseline) {
    constexpr uintptr_t names_rva = 0x5032f20;
    const uintptr_t table = mem::g_base + kHandlingTable;
    if (source < table || (source - table) % kHandlingSize != 0) return false;
    const uintptr_t index = (source - table) / kHandlingSize;
    if (index >= 210 || mem::field<int32_t>(source, 0) != static_cast<int32_t>(index) ||
        std::memcmp(&mem::at<uint8_t>(names_rva), "LANDSTAL", 8) != 0) return false;
    const char* entry = &mem::at<char>(names_rva + index * 14);
    const char* end = static_cast<const char*>(std::memchr(entry, 0, 14));
    if (!end || end == entry) return false;
    const std::string name(entry, end);
    static std::vector<uint8_t> file;
    if (file.empty()) file = gamefiles::read("DATA\\HANDLING.CFG");
    if (file.empty()) file = gamefiles::content_if_there("OriginalData/GTASA/data/handling.cfg");
    if (file.empty() || !parse_handling_baseline(std::string(file.begin(), file.end()), name, baseline)) return false;
    auto same = [](float a, float b) {
        return std::isfinite(b) && std::fabs(a - b) <= std::max(0.001f, std::fabs(a) * 0.00001f);
    };
    const float accel_scale = baseline.drive == '4' ? 0.25f : 0.5f;
    const bool matches = same(baseline.mass, mem::field<float>(source, 4)) &&
           same(baseline.turn_mass, mem::field<float>(source, 12)) &&
           same(baseline.drag, mem::field<float>(source, 16)) &&
           same(baseline.acceleration * 0.0004f * accel_scale, mem::field<float>(source, 124)) &&
           same(baseline.brake * 0.0004f, mem::field<float>(source, 148)) &&
           same(baseline.damage * 2000.0f / baseline.mass, mem::field<float>(source, 200)) &&
           same(converted_baseline_velocity(baseline, static_cast<int>(index), mem::field<uint32_t>(source, 208)),
                mem::field<float>(source, 132)) &&
           baseline.submerged == mem::field<uint8_t>(source, 32) &&
           baseline.gears == mem::field<uint8_t>(source, 118) &&
           static_cast<uint8_t>(baseline.drive) == mem::field<uint8_t>(source, 116);
    if (!matches) SLOG("vehicle handling: raw %s does not match loaded base", name.c_str());
    return matches;
}

bool make_handling(uint8_t* destination, uintptr_t source, const std::vector<Override>& overrides) {
    alignas(16) uint8_t candidate[kHandlingSize];
    std::memcpy(candidate, reinterpret_cast<const void*>(source), sizeof(candidate));
    const uintptr_t data = reinterpret_cast<uintptr_t>(candidate);
    auto has_raw = [&](uint16_t offset) {
        return std::any_of(overrides.begin(), overrides.end(), [offset](const Override& o) { return o.kind == 0 && o.offset == offset; });
    };
    if (!has_raw(124) || !has_raw(132) || !has_raw(148) || !has_raw(200)) {
        RawHandlingBaseline raw;
        if (!raw_baseline(source, raw)) {
            SLOG("vehicle handling: base raw data unavailable or mismatched; partial conversion refused");
            return false;
        }
        mem::field<float>(data, 124) = raw.acceleration;
        mem::field<float>(data, 132) = raw.velocity;
        mem::field<float>(data, 148) = raw.brake;
        mem::field<float>(data, 200) = raw.damage;
        DLOG("vehicle handling: restored raw baseline for partial conversion");
    }
    for (const Override& o : overrides) {
        if (!valid_override(o)) return false;
        if (o.kind == 1) candidate[o.offset] = static_cast<uint8_t>(o.value);
        else if (o.kind == 2 || o.kind == 4) mem::field<uint32_t>(data, o.offset) = o.kind == 4 ? o.raw : static_cast<uint32_t>(o.value);
        else if (o.kind == 3) std::memcpy(candidate + o.offset, o.text.data(), o.text.size());
        else mem::field<float>(data, o.offset) = o.value;
    }
    for (const Override& o : overrides)
        if (o.kind == 4) DLOG("vehicle prototype: handling uint32 offset %u value %#x", o.offset, o.raw);
    if (std::any_of(overrides.begin(), overrides.end(), [](const Override& o) { return o.offset >= 172 && o.offset <= 196; }) &&
        mem::field<float>(data, 184) <= mem::field<float>(data, 188)) return false;
    const float mass = mem::field<float>(data, 4);
    const float velocity = mem::field<float>(data, 132);
    const uint8_t submerged = candidate[32], gears = candidate[118];
    if (!std::isfinite(mass) || mass <= 0.0f || !submerged || gears < 1 || gears > 5 ||
        !std::isfinite(velocity) || velocity <= 0.0f || velocity > 1000.0f) return false;
    mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(kHandlingConvert)(0, data);
    SLOG("vehicle handling: suspension force=%.3f damping=%.3f highspeed=%.3f upper=%.3f lower=%.3f bias=%.3f antidive=%.3f",
         mem::field<float>(data, 172), mem::field<float>(data, 176), mem::field<float>(data, 180),
         mem::field<float>(data, 184), mem::field<float>(data, 188), mem::field<float>(data, 192), mem::field<float>(data, 196));
    const float converted_mass = mem::field<float>(data, 4);
    const float source_mass = mem::field<float>(source, 4);
    SLOG("vehicle handling: mass input=%.3f converted=%.3f base=%.3f", mass, converted_mass, source_mass);
    DLOG("vehicle handling: converted/base accel=%.7f/%.7f velocity=%.6f/%.6f brake=%.7f/%.7f damage=%.6f/%.6f",
         mem::field<float>(data, 124), mem::field<float>(source, 124), mem::field<float>(data, 132),
         mem::field<float>(source, 132), mem::field<float>(data, 148), mem::field<float>(source, 148),
         mem::field<float>(data, 200), mem::field<float>(source, 200));
    if (!std::isfinite(converted_mass) || converted_mass <= 0.0f ||
        std::fabs(converted_mass - mass) > std::max(0.01f, std::fabs(mass) * 0.00001f)) return false;
    std::memcpy(destination, candidate, sizeof(candidate));
    return true;
}

struct Definition {
    int external = 0;
    int slot = 0;
    int base = 0;
    int audio_base = 0;
    std::wstring display_name;
    std::string asset;
    std::string col3;
    std::vector<Override> overrides;
    float wheel_offsets[4] = {};
    std::vector<uint8_t> downloaded_col3;
    std::vector<uint8_t> pending_col3;
};

struct ModelState {
    alignas(16) uint8_t info[kVehicleInfoSize] = {};
    alignas(16) uint8_t entry[kEntrySize] = {};
    alignas(16) uint8_t handling[kHandlingSize] = {};
    bool requested = false;
    bool made = false;
    bool failed = false;
    bool handling_copied = false;
    uint8_t* wrapper = nullptr;
    uintptr_t asset_manager = 0;
    ue::Ref mesh;
    std::vector<uint8_t> col_blob;
};

std::map<int, Definition> g_defs;
std::map<int, int> g_slots;
ModelState g_states[kSlotCount];
using WheelPositionFn = uintptr_t(__fastcall*)(uintptr_t, int, float*);
WheelPositionFn g_wheel_position = nullptr;

uintptr_t __fastcall wheel_position(uintptr_t model, int wheel, float* position) {
    const uintptr_t caller = reinterpret_cast<uintptr_t>(_ReturnAddress());
    const uintptr_t result = g_wheel_position(model, wheel, position);
    if (caller != mem::g_base + 0x1379e9f || !position || wheel < 0 || wheel > 3) return result;
    for (const auto& entry : g_defs) {
        const Definition& def = entry.second;
        if (def.slot < kFirstSlot || def.slot > kLastSlot) continue;
        const ModelState& state = g_states[def.slot - kFirstSlot];
        if (!state.made || reinterpret_cast<uintptr_t>(state.info) != model) continue;
        if (!std::isfinite(position[1]) || !std::isfinite(position[2]) ||
            std::fabs(position[1]) > 20.0f || std::fabs(position[2]) > 20.0f) return result;
        const int axle = wheel & 1;
        const float old_y = position[1], old_z = position[2];
        position[1] += def.wheel_offsets[axle];
        position[2] += def.wheel_offsets[2 + axle];
        if (def.wheel_offsets[axle] != 0.0f || def.wheel_offsets[2 + axle] != 0.0f)
            SLOG("vehicle suspension: model %d wheel %d collision y %.3f->%.3f z %.3f->%.3f", def.external,
                 wheel, old_y, position[1], old_z, position[2]);
        break;
    }
    return result;
}

std::set<std::wstring> g_mounted_paks;

bool mount_downloaded_pak(const std::wstring& path) {
    if (g_mounted_paks.count(path)) return true;
    constexpr uintptr_t platform_fn = 0x1971cf0, mount_fn = 0x2f608a0;
    static const bool checked = hooks::check("vehicle pak platform", &mem::at<uint8_t>(platform_fn),
        "48 83 EC 28 65 48 8B 04 25 58 00 00 00 BA 68 02 00 00 48 8B 08 8B 04 0A") &&
        hooks::check("vehicle pak mount", &mem::at<uint8_t>(mount_fn),
        "40 53 48 83 EC 20 49 8B D9 E8 22 FE FF FF 48 85 C0 74 1A 48 85 DB 74 0D");
    if (!checked || path.empty() || path.size() >= INT32_MAX) return false;
    const uintptr_t root = mem::fn<uintptr_t(__fastcall*)()>(platform_fn)();
    uintptr_t platform = root ? mem::field<uintptr_t>(root, 0) : 0;
    for (int i = 0; platform && i < 16; ++i) {
        const uintptr_t vtable = mem::field<uintptr_t>(platform, 0);
        if (!vtable) return false;
        const auto name_fn = reinterpret_cast<const wchar_t* (__fastcall*)(uintptr_t)>(mem::field<uintptr_t>(vtable, 104));
        const auto next_fn = reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t)>(mem::field<uintptr_t>(vtable, 88));
        if (!name_fn || !next_fn) return false;
        const wchar_t* name = name_fn(platform);
        if (name && std::wcscmp(name, L"PakFile") == 0) {
            const int32_t length = static_cast<int32_t>(path.size() + 1);
            ue::String filename{path.c_str(), length, length};
            const bool ok = mem::fn<bool(__fastcall*)(uintptr_t, const ue::String*, uint32_t, uintptr_t)>(mount_fn)(
                platform, &filename, 0xffffffffu, 0);
            SLOG("vehicle asset: pak mount %s", ok ? "ok" : "failed");
            if (ok) g_mounted_paks.insert(path);
            return ok;
        }
        platform = next_fn(platform);
    }
    return false;
}

ModelState* find_slot(int slot) {
    return slot >= kFirstSlot && slot <= kLastSlot ? &g_states[slot - kFirstSlot] : nullptr;
}

const Definition* find_def(int slot) {
    auto it = g_slots.find(slot);
    return it == g_slots.end() ? nullptr : &g_defs[it->second];
}

using InitVehicleAudioFn = uintptr_t(__fastcall*)(uintptr_t, uintptr_t);
InitVehicleAudioFn original_vehicle_audio = nullptr;

uintptr_t __fastcall init_vehicle_audio(uintptr_t audio, uintptr_t vehicle) {
    if (!vehicle) return original_vehicle_audio(audio, vehicle);
    int16_t& model = mem::field<int16_t>(vehicle, off::kEntityModel);
    const int16_t slot = model;
    const Definition* def = find_def(slot);
    if (!def || def->base < 400 || def->base > 611)
        return original_vehicle_audio(audio, vehicle);
    const int requested = def->audio_base ? def->audio_base : def->base;
    const uintptr_t requested_info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(requested) * sizeof(uintptr_t));
    const int base = requested_info ? requested : def->base;
    if (!requested_info) SLOG("vehicle audio: stock model %d unavailable; using base %d", requested, base);
    const int external = def->external;
    struct RestoreModel {
        int16_t& model;
        int16_t value;
        ~RestoreModel() { model = value; }
    } restore{model, slot};
    model = static_cast<int16_t>(base);
    const uintptr_t result = original_vehicle_audio(audio, vehicle);
    SLOG("vehicle audio: model %d slot %d initialized using stock model %d", external, slot, base);
    return result;
}

struct SoftPath { ue::Name name; ue::String sub_path; };
static_assert(sizeof(SoftPath) == 24);
struct SoftObject {
    int32_t weak_index = -1, weak_serial = 0;
    int32_t tag = 0, pad = 0;
    SoftPath path;
};
static_assert(sizeof(SoftObject) == 40);

uintptr_t& model_info(int id) {
    return mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(id) * sizeof(uintptr_t));
}

uintptr_t stream_info(int id) {
    return mem::g_base + off::kStreamingInfos + static_cast<uintptr_t>(id) * off::kStreamingInfoSize;
}

struct ModelAudit {
    uintptr_t info = 0, collision = 0, data = 0, lines = 0, mesh = 0;
    int stream = -1, refs = -1, mesh_alive = -1, vehicles = 0;
};

ModelAudit inspect_model(int id) {
    ModelAudit result;
    result.info = model_info(id);
    if (!result.info || mem::field<uintptr_t>(result.info, 0) != mem::g_base + kVehicleVtable) return result;
    result.stream = mem::field<uint8_t>(stream_info(id), off::kStreamingState);
    result.refs = mem::field<int16_t>(result.info, off::kModelRefs);
    result.collision = mem::field<uintptr_t>(result.info, off::kModelCollision);
    if (result.collision) result.data = mem::field<uintptr_t>(result.collision, off::kCollisionData);
    if (result.data) result.lines = mem::field<uintptr_t>(result.data, 0x18);
    if (ModelState* state = find_slot(id); state && state->made) {
        result.mesh = state->mesh.object;
        result.mesh_alive = ue::there(state->mesh) ? 1 : 0;
    }
    const pool::Pool* vehicles = mem::at<pool::Pool*>(off::kVehiclePool);
    if (vehicles && vehicles->objects && vehicles->flags) {
        for (int32_t i = 0; i < vehicles->size; ++i) {
            if (vehicles->flags[i] & 0x80) continue;
            const uintptr_t car = reinterpret_cast<uintptr_t>(vehicles->objects) + static_cast<uintptr_t>(i) * off::kVehicleSize;
            if (mem::field<int16_t>(car, off::kEntityModel) == id) ++result.vehicles;
        }
    }
    return result;
}

int separate(uintptr_t a, uintptr_t b) { return a && b ? (a != b ? 1 : 0) : -1; }

void log_model_check(const Definition& def) {
    const ModelAudit own = inspect_model(def.slot);
    const ModelAudit base = inspect_model(def.base);
    SLOG("vehicle check: model=%d slot=%d vehicles=%d stream=%d refs=%d mesh_alive=%d base=%d base_vehicles=%d base_stream=%d collision_separate=%d data_separate=%d lines_separate=%d",
         def.external, def.slot, own.vehicles, own.stream, own.refs, own.mesh_alive, def.base, base.vehicles, base.stream,
         separate(own.collision, base.collision), separate(own.data, base.data), separate(own.lines, base.lines));
    for (const auto& item : g_defs) {
        const Definition& peer = item.second;
        if (peer.external == def.external || peer.base != def.base) continue;
        const ModelAudit other = inspect_model(peer.slot);
        if (!other.info) continue;
        SLOG("vehicle check: model=%d peer=%d vehicles=%d stream=%d refs=%d mesh_alive=%d shared_mesh=%d collision_separate=%d data_separate=%d lines_separate=%d",
             def.external, peer.external, other.vehicles, other.stream, other.refs, other.mesh_alive,
             own.mesh && other.mesh ? (own.mesh == other.mesh ? 1 : 0) : -1,
             separate(own.collision, other.collision), separate(own.data, other.data), separate(own.lines, other.lines));
    }
}

bool signatures() {
    static const bool ok = hooks::check("vehicle prototype collision", &mem::at<uint8_t>(kLoadCollision), kSigCollision) &&
                           hooks::check("vehicle prototype structure", &mem::at<uint8_t>(kSetVehicle), kSigVehicle) &&
                           hooks::check("vehicle prototype assets", &mem::at<uint8_t>(kSetEntry), kSigEntry) &&
                           hooks::check("vehicle prototype release", &mem::at<uint8_t>(kReleaseVehicle), kSigRelease) &&
                           hooks::check("vehicle prototype register assets", &mem::at<uint8_t>(kRegisterAssets), kSigRegisterAssets) &&
                           hooks::check("vehicle prototype unregister assets", &mem::at<uint8_t>(kUnregisterAssets), kSigUnregisterAssets) &&
                           hooks::check("vehicle prototype suspension", &mem::at<uint8_t>(kSetupSuspension), kSigSetupSuspension) &&
                           hooks::check("vehicle prototype vehicle collision", &mem::at<uint8_t>(kVehicleCollision), kSigVehicleCollision) &&
                           hooks::check("vehicle prototype handling", &mem::at<uint8_t>(kHandlingConvert), kSigHandlingConvert) &&
                           hooks::check("vehicle prototype read collision", &mem::at<uint8_t>(off::kFnReadCollision), off::kSigReadCollision) &&
                           hooks::check("vehicle prototype allocate collision", &mem::at<uint8_t>(kAllocColModel), kSigAllocColModel) &&
                           hooks::check("vehicle prototype free collision", &mem::at<uint8_t>(kFreeColModel), kSigFreeColModel);
    return ok;
}

int free_slot() {
    for (int slot = kFirstSlot; slot <= kLastSlot; ++slot) {
        ModelState* s = find_slot(slot);
        if (g_slots.count(slot) || !s || s->made || s->failed || model_info(slot) ||
            mem::field<uint8_t>(stream_info(slot), off::kStreamingState)) continue;
        return slot;
    }
    return 0;
}

bool register_mesh(ModelState& s, int model, uintptr_t mesh, const ue::Name& name) {
    const uintptr_t manager = mem::at<uintptr_t>(kAssetManager);
    if (!manager) return false;
    const int32_t before = mem::field<int32_t>(manager, 136);
    if (before < 0 || before > 100000) return false;
    const uintptr_t existing = mem::field<uintptr_t>(manager, 128);
    if (before && !existing) return false;
    for (int32_t i = 0; i < before; ++i) {
        const uintptr_t record = existing + static_cast<uintptr_t>(i) * 72;
        if (mem::field<int32_t>(record, 64) == model && mem::field<uintptr_t>(record, 16) == manager &&
            mem::field<uintptr_t>(record, 24) == manager + 40) return false;
    }
    SoftPath path{name, {}};
    ue::Array<SoftPath> paths{&path, 1, 1};
    uintptr_t context[2] = {manager, manager + 40};
    mem::fn<uintptr_t(__fastcall*)(uintptr_t, uintptr_t, int, uintptr_t, int)>(kRegisterAssets)(
        manager, reinterpret_cast<uintptr_t>(&paths), model, reinterpret_cast<uintptr_t>(context), 65);
    const int32_t count = mem::field<int32_t>(manager, 136);
    const uintptr_t records = mem::field<uintptr_t>(manager, 128);
    if (count != before + 1 || !records) return false;
    const uintptr_t record = records + static_cast<uintptr_t>(before) * 72;
    const uintptr_t objects = mem::field<uintptr_t>(record, 0);
    const bool matches = mem::field<int32_t>(record, 64) == model &&
                         mem::field<uintptr_t>(record, 16) == manager &&
                         mem::field<uintptr_t>(record, 24) == manager + 40;
    if (!matches || mem::field<int32_t>(record, 8) != 1 || !objects || mem::field<uintptr_t>(objects, 0) != mesh) {
        if (matches) mem::fn<char(__fastcall*)(uintptr_t, int, uintptr_t)>(kUnregisterAssets)(manager, model, manager + 40);
        return false;
    }
    s.asset_manager = manager;
    s.mesh = ue::ref_to(mesh);
    return true;
}

void unregister_mesh(ModelState& s, int model) {
    if (s.asset_manager && mem::at<uintptr_t>(kAssetManager) == s.asset_manager)
        mem::fn<char(__fastcall*)(uintptr_t, int, uintptr_t)>(kUnregisterAssets)(s.asset_manager, model, s.asset_manager + 40);
    s.asset_manager = 0;
    s.mesh = {};
}

}  // namespace

void load() {}

void reset() {
    g_defs.clear();
    g_slots.clear();
    vehicleasset::reset();
    for (auto& state : g_states) {
        if (!state.made) {
            state.requested = false;
            state.failed = false;
        }
    }
    SLOG("vehicle prototype: server definitions cleared");
}

bool is_custom(int external) {
    load();
    return g_defs.count(external) != 0;
}

int game_model(int external) {
    load();
    auto it = g_defs.find(external);
    return it == g_defs.end() ? 0 : it->second.slot;
}

int external_model(int slot) {
    load();
    auto it = g_slots.find(slot);
    return it == g_slots.end() ? slot : it->second;
}

const wchar_t* display_name_for_key(const char* key) {
    if (!key) return nullptr;
    static wchar_t text[128] = {};
    for (const auto& entry : g_defs) {
        const Definition& def = entry.second;
        if (def.display_name.empty() || def.slot < kFirstSlot || def.slot > kLastSlot) continue;
        const ModelState& state = g_states[def.slot - kFirstSlot];
        if (!state.made || key != reinterpret_cast<const char*>(state.info + 122)) continue;
        const size_t length = std::min(def.display_name.size(), std::size(text) - 1);
        std::wmemcpy(text, def.display_name.data(), length);
        text[length] = 0;
        return text;
    }
    return nullptr;
}

void install() {
    hooks::attach("vehicle audio initializer", &mem::at<uint8_t>(0x101f420),
        "40 53 41 57 48 83 EC 48 48 89 6C 24 68 4C 8D 3D CC 0B FE FE 48 89 7C 24 40",
        reinterpret_cast<void*>(&init_vehicle_audio), reinterpret_cast<void**>(&original_vehicle_audio));
    hooks::attach("vehicle suspension wheel positions", &mem::at<uint8_t>(0x120ed00),
        "48 89 5C 24 20 55 56 57 41 56 41 57 48 8D 6C 24 C9 48 81 EC 90 00 00 00",
        reinterpret_cast<void*>(&wheel_position), reinterpret_cast<void**>(&g_wheel_position));
}

bool on_rpc(net::BitStream in) {
    uint8_t action = 0, count = 0;
    uint32_t external = 0;
    uint16_t base = 0, slot = 0;
    std::string asset, col3;
    if (!in.read_u8(action)) return true;
    if (action == 9) {
        if (!in.read_u32(external)) return true;
        auto it = g_defs.find(static_cast<int>(external));
        if (it != g_defs.end()) log_model_check(it->second);
        return true;
    }
    if (action == 8) {
        std::string name;
        if (!in.read_u32(external) || !in.read_str8(name) || name.size() > 96) return true;
        auto it = g_defs.find(static_cast<int>(external));
        if (it == g_defs.end()) return true;
        if (std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; })) return true;
        std::wstring wide;
        if (!name.empty()) {
            UINT codepage = CP_UTF8;
            DWORD flags = MB_ERR_INVALID_CHARS;
            int length = MultiByteToWideChar(codepage, flags, name.data(), static_cast<int>(name.size()), nullptr, 0);
            if (!length) {
                codepage = 874;
                flags = 0;
                length = MultiByteToWideChar(codepage, flags, name.data(), static_cast<int>(name.size()), nullptr, 0);
            }
            if (length <= 0 || length >= 128) return true;
            wide.resize(length);
            if (MultiByteToWideChar(codepage, flags, name.data(), static_cast<int>(name.size()), wide.data(), length) != length) return true;
        }
        it->second.display_name = std::move(wide);
        SLOG("vehicle prototype: server name received for model %u", external);
        return true;
    }
    if (action == 7) {
        uint16_t audio_base = 0;
        if (!in.read_u32(external) || !in.read_u16(audio_base) ||
            (audio_base != 0 && (audio_base < 400 || audio_base > 611))) return true;
        auto it = g_defs.find(static_cast<int>(external));
        if (it == g_defs.end()) return true;
        it->second.audio_base = audio_base;
        SLOG("vehicle audio: model %u stock audio %u; recreate vehicle", external, audio_base);
        return true;
    }
    if (action == 6) {
        float values[4];
        if (!in.read_u32(external)) return true;
        auto it = g_defs.find(static_cast<int>(external));
        if (it == g_defs.end()) return true;
        for (float& value : values)
            if (!in.read_float(value) || !std::isfinite(value) || std::fabs(value) > 0.5f) return true;
        std::memcpy(it->second.wheel_offsets, values, sizeof(values));
        SLOG("vehicle suspension: model %u wheel offsets frontY=%.3f rearY=%.3f frontZ=%.3f rearZ=%.3f; recreate vehicle", external, values[0], values[1], values[2], values[3]);
        return true;
    }
    if (action == 5) {
        uint32_t size = 0; std::string url, hash;
        if (in.read_u32(external) && in.read_u32(size) && in.read_str8(url) && in.read_str8(hash) &&
            g_defs.count(static_cast<int>(external))) vehicleasset::request(static_cast<int>(external), url, size, hash);
        return true;
    }
    if (action == 4) {
        uint32_t total = 0, offset = 0;
        uint16_t length = 0;
        if (!in.read_u32(external) || !in.read_u32(total) || !in.read_u32(offset) || !in.read_u16(length)) return true;
        auto it = g_defs.find(static_cast<int>(external));
        if (it == g_defs.end() || total < 121 || total > 65536 || !length || length > 512 ||
            offset > total || length > total - offset) return true;
        auto& pending = it->second.pending_col3;
        if (!offset) pending.clear();
        if (pending.size() != offset) { pending.clear(); return true; }
        const size_t old = pending.size();
        pending.resize(old + length);
        if (!in.read_bytes(pending.data() + old, length)) { pending.clear(); return true; }
        if (pending.size() == total) {
            if (valid_col3(pending)) {
                it->second.downloaded_col3.swap(pending);
                SLOG("vehicle prototype: received collision for model %u (%u bytes)", external, total);
            } else SLOG("vehicle prototype: rejected downloaded collision for model %u", external);
            pending.clear();
        }
        return true;
    }
    if (action == 2) {
        if (!in.read_u32(external)) return true;
        auto it = g_defs.find(static_cast<int>(external));
        if (it != g_defs.end()) {
            g_slots.erase(it->second.slot);
            g_defs.erase(it);
            SLOG("vehicle prototype: undefined model %u", external);
        }
        return true;
    }
    if (action == 3) {
        if (!in.read_u32(external) || !in.read_u8(count) || count > kMaxOverrides) return true;
        auto it = g_defs.find(static_cast<int>(external));
        if (it == g_defs.end()) return true;
        std::vector<Override> overrides;
        for (int i = 0; i < count; ++i) {
            uint16_t offset = 0;
            uint8_t kind = 0;
            float value = 0;
            if (!in.read_u16(offset) || !in.read_u8(kind)) return true;
            Override o{offset, kind};
            if (kind == 4) { if (!in.read_u32(o.raw)) return true; }
            else { if (!in.read_float(value)) return true; o.value = value; }
            if (kind == 3 || kind > 4 || !valid_override(o)) {
                SLOG("vehicle prototype: rejected unsafe handling override at %u", offset);
                return true;
            }
            overrides.push_back(o);
        }
        const int model_slot = it->second.slot;
        ModelState* state = find_slot(model_slot);
        const pool::Pool* vehicles = mem::at<pool::Pool*>(off::kVehiclePool);
        if (state && state->made && vehicles && vehicles->objects && vehicles->flags) {
            struct StockSnapshot { int32_t slot; uintptr_t handling; float mass, handling_mass, acceleration, velocity, brake, force, upper, lower; };
            std::vector<StockSnapshot> stock;
            for (int32_t i = 0; i < vehicles->size; ++i) {
                if (vehicles->flags[i] & 0x80) continue;
                const uintptr_t car = reinterpret_cast<uintptr_t>(vehicles->objects) + static_cast<uintptr_t>(i) * off::kVehicleSize;
                if (mem::field<int16_t>(car, off::kEntityModel) != it->second.base ||
                    mem::field<uintptr_t>(car, 0) != mem::g_base + kAutomobileVtable) continue;
                const uintptr_t handling = mem::field<uintptr_t>(car, off::kVehicleHandling);
                if (handling) stock.push_back({i, handling, mem::field<float>(car, 196), mem::field<float>(handling, 4),
                    mem::field<float>(handling, 124), mem::field<float>(handling, 132), mem::field<float>(handling, 148),
                    mem::field<float>(handling, 172), mem::field<float>(handling, 184), mem::field<float>(handling, 188)});
            }
            const uintptr_t ours = reinterpret_cast<uintptr_t>(state->info);
            const uintptr_t source = mem::g_base + kHandlingTable +
                static_cast<uintptr_t>(static_cast<uint8_t>(mem::field<int16_t>(ours, 146))) * kHandlingSize;
            if (!overrides.empty() && !make_handling(state->handling, source, overrides)) {
                SLOG("vehicle prototype: rejected unsafe handling for model %u", external);
                return true;
            }
            it->second.overrides = overrides;
            state->handling_copied = !overrides.empty();
            int applied = 0;
            for (int32_t i = 0; i < vehicles->size; ++i) {
                if (vehicles->flags[i] & 0x80) continue;
                const uintptr_t vehicle = reinterpret_cast<uintptr_t>(vehicles->objects) + static_cast<uintptr_t>(i) * off::kVehicleSize;
                if (mem::field<int16_t>(vehicle, off::kEntityModel) != model_slot ||
                    mem::field<uintptr_t>(vehicle, 0) != mem::g_base + kAutomobileVtable) continue;
                const uintptr_t handling = overrides.empty() ? source : reinterpret_cast<uintptr_t>(state->handling);
                mem::field<uintptr_t>(vehicle, off::kVehicleHandling) = handling;
                mem::field<float>(vehicle, 196) = mem::field<float>(handling, 4);
                mem::field<float>(vehicle, 200) = mem::field<float>(handling, 12);
                mem::field<float>(vehicle, 208) = mem::field<float>(handling, 16) * 0.0005f;
                mem::field<float>(vehicle, 216) = mem::field<float>(handling, 36);
                std::memcpy(reinterpret_cast<void*>(vehicle + 220), reinterpret_cast<const void*>(handling + 20), 12);
                mem::field<uint32_t>(vehicle, off::kVehicleFlags) = mem::field<uint32_t>(handling, 208);
                ensure_suspension(vehicle);
                mem::fn<void(__fastcall*)(uintptr_t)>(kSetupSuspension)(vehicle);
                SLOG("vehicle handling: model %u update handling_mass=%.3f vehicle_mass=%.3f base_mass=%.3f", external,
                     mem::field<float>(handling, 4), mem::field<float>(vehicle, 196), mem::field<float>(source, 4));
                ++applied;
            }
            if (stock.empty()) DLOG("vehicle handling: no stock model %d available for comparison", it->second.base);
            for (const auto& before : stock) {
                if (vehicles->flags[before.slot] & 0x80) continue;
                const uintptr_t car = reinterpret_cast<uintptr_t>(vehicles->objects) + static_cast<uintptr_t>(before.slot) * off::kVehicleSize;
                if (mem::field<int16_t>(car, off::kEntityModel) != it->second.base) continue;
                const uintptr_t handling = mem::field<uintptr_t>(car, off::kVehicleHandling);
                if (!handling) continue;
                const bool unchanged = handling == before.handling && mem::field<float>(car, 196) == before.mass &&
                    mem::field<float>(handling, 4) == before.handling_mass &&
                    mem::field<float>(handling, 124) == before.acceleration && mem::field<float>(handling, 132) == before.velocity &&
                    mem::field<float>(handling, 148) == before.brake && mem::field<float>(handling, 172) == before.force &&
                    mem::field<float>(handling, 184) == before.upper && mem::field<float>(handling, 188) == before.lower;
                SLOG("vehicle handling: stock %d slot=%d unchanged=%d mass_before=%.3f mass_after=%.3f handling_mass_before=%.3f handling_mass_after=%.3f accel=%.7f velocity=%.6f brake=%.7f suspension=%.3f/%.3f/%.3f",
                     it->second.base, before.slot, unchanged, before.mass, mem::field<float>(car, 196), before.handling_mass,
                     mem::field<float>(handling, 4), mem::field<float>(handling, 124),
                     mem::field<float>(handling, 132), mem::field<float>(handling, 148), mem::field<float>(handling, 172),
                     mem::field<float>(handling, 184), mem::field<float>(handling, 188));
            }
            SLOG("vehicle prototype: updated handling for model %u (%u overrides, %d vehicles)", external, count, applied);
        } else {
            it->second.overrides = overrides;
            SLOG("vehicle prototype: stored handling for model %u (%u overrides)", external, count);
        }
        return true;
    }
    if (action != 1 || !in.read_u32(external) || !in.read_u16(base) || !in.read_u16(slot) ||
        !in.read_str8(asset) || !in.read_str8(col3) || !in.read_u8(count)) return true;
    if (external < static_cast<uint32_t>(kMinExternal) || external > static_cast<uint32_t>(kMaxExternal) ||
        base < 400 || base > 2000 || asset.empty() || asset.size() > 240 || col3.size() > 240 || count > kMaxOverrides) {
        SLOG("vehicle prototype: rejected model definition %u", external);
        return true;
    }
    auto existing = g_defs.find(static_cast<int>(external));
    Definition def;
    def.external = static_cast<int>(external);
    def.base = base;
    def.asset = asset;
    def.col3 = col3;
    def.slot = slot ? slot : existing != g_defs.end() ? existing->second.slot : free_slot();
    auto owner = g_slots.find(def.slot);
    if (!def.slot || def.slot < kFirstSlot || def.slot > kLastSlot ||
        (owner != g_slots.end() && owner->second != def.external)) {
        SLOG("vehicle prototype: no free slot for model %u", external);
        return true;
    }
    for (int i = 0; i < count; ++i) {
        uint16_t offset = 0;
        uint8_t kind = 0;
        float value = 0;
        if (!in.read_u16(offset) || !in.read_u8(kind)) return true;
        Override o{offset, kind};
        if (kind == 4) { if (!in.read_u32(o.raw)) return true; }
        else { if (!in.read_float(value)) return true; o.value = value; }
        if (kind == 3 || kind > 4 || !valid_override(o)) {
            SLOG("vehicle prototype: rejected unsafe handling override at %u", offset);
            return true;
        }
        def.overrides.push_back(o);
    }
    if (existing != g_defs.end()) g_slots.erase(existing->second.slot);
    g_defs[def.external] = def;
    g_slots[def.slot] = def.external;
    SLOG("vehicle prototype: defined model %u -> slot %d (base %d, asset %s)", external, def.slot, base,
         asset.c_str());
    return true;
}

State prepare(int slot) {
    load();
    const Definition* def = find_def(slot);
    ModelState* state = find_slot(slot);
    if (!def || !state) return State::unavailable;
    ModelState& s = *state;
    const int base_model = def->base;
    if (s.failed) return State::unavailable;
    const uintptr_t ours = reinterpret_cast<uintptr_t>(s.info);
    if (s.made) {
        if (model_info(slot) == ours && mem::field<uint8_t>(stream_info(slot), off::kStreamingState) == off::kStreamingLoaded &&
            ue::there(s.mesh) && mem::at<uintptr_t>(kAssetManager) == s.asset_manager)
            return State::ready;
        SLOG("vehicle prototype: the model table changed; restart required");
        s.failed = true;
        return State::unavailable;
    }
    if (!signatures() || model_info(slot) || mem::field<uint8_t>(stream_info(slot), off::kStreamingState)) {
        SLOG("vehicle prototype: the model slot %d is unavailable", slot);
        s.failed = true;
        return State::unavailable;
    }
    if (!s.requested) {
        if (!native::is_vehicle_model(base_model)) return State::waiting;
        native::request_model(base_model);
        s.requested = true;
    }
    if (!native::model_loaded(base_model)) return State::waiting;

    if (!def->col3.empty() && def->downloaded_col3.empty()) return State::waiting;
    std::wstring asset_path;
    const auto download = vehicleasset::state(def->external, asset_path);
    if (download != vehicleasset::State::ready) return State::waiting;
    if (!ue::ready() || !vehicleasset::verify(def->external) || !mount_downloaded_pak(asset_path)) return State::waiting;
    ue::Name asset_name;
    if (!ue::make_name(def->asset, asset_name)) return State::waiting;
    const uintptr_t mesh = ue::load_object(def->asset);
    const uintptr_t mesh_class = ue::find_class("SkeletalMesh");
    if (!mesh || !mesh_class || !ue::is_a(mesh, mesh_class) || !register_mesh(s, slot, mesh, asset_name)) {
        SLOG("vehicle prototype: model %d mesh could not be loaded or retained: %s", def->external,
             def->asset.c_str());
        s.failed = true;
        return State::unavailable;
    }

    const uintptr_t base = model_info(base_model);
    const uintptr_t entry = base ? mem::field<uintptr_t>(base, off::kModelEntry) : 0;
    const uintptr_t collision_data = entry ? mem::field<uintptr_t>(entry, 0x78) : 0;
    const pool::Pool* structures = mem::at<pool::Pool*>(kStructurePool);
    if (!base || mem::field<uintptr_t>(base, 0) != mem::g_base + kVehicleVtable || !entry || !collision_data ||
        mem::field<int32_t>(entry, off::kEntryModel) != base_model || !structures || pool::free_slots(structures) < 1 ||
        mem::at<uintptr_t>(kCollisionTarget)) {
        SLOG("vehicle prototype: the base model %d is not ready", base_model);
        unregister_mesh(s, slot);
        s.failed = true;
        return State::unavailable;
    }
    uint8_t* wrapper = limits::allocate(32);
    if (!wrapper) {
        SLOG("vehicle prototype: no memory for the model");
        unregister_mesh(s, slot);
        s.failed = true;
        return State::unavailable;
    }

    mem::field<uint8_t>(stream_info(base_model), off::kStreamingFlags) |= off::kStreamingGameNeeds;
    std::memcpy(s.info, reinterpret_cast<const void*>(base), sizeof(s.info));
    mem::field<int16_t>(ours, off::kModelRefs) = 0;
    mem::field<uintptr_t>(ours, off::kModelCollision) = 0;
    mem::field<uintptr_t>(ours, off::kModelPicture) = 0;
    std::memset(s.info + off::kModelEffectsList, 0, 16);
    mem::field<uintptr_t>(ours, off::kModelEntry) = 0;
    mem::field<uintptr_t>(ours, off::kModelVehicleParts) = 0;
    mem::field<uint16_t>(ours, off::kModelFlags) &= static_cast<uint16_t>(~0x880u);
    mem::field<uint32_t>(stream_info(slot), off::kStreamingLinks) = 0xffffffff;
    model_info(slot) = ours;
    std::memset(wrapper, 0, 32);
    *reinterpret_cast<uintptr_t*>(wrapper) = mem::g_base + kWrapperVtable;

    std::memcpy(s.entry, reinterpret_cast<const void*>(entry), sizeof(s.entry));
    mem::field<int32_t>(reinterpret_cast<uintptr_t>(s.entry), off::kEntryModel) = slot;
    SoftObject mesh_object;
    mesh_object.path.name = asset_name;
    mem::field<SoftObject>(reinterpret_cast<uintptr_t>(s.entry), 0x18) = mesh_object;
    const uintptr_t our_entry = reinterpret_cast<uintptr_t>(s.entry);
    mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(kSetEntry)(ours, our_entry);

    uintptr_t col_source = collision_data;
    if (!def->col3.empty()) {
        if (!def->downloaded_col3.empty()) {
            s.col_blob = def->downloaded_col3;
            const uint32_t packed = static_cast<uint32_t>(s.col_blob.size() - 96);
            std::memcpy(s.col_blob.data() + 16, &packed, 4);
        } else {
            model_info(slot) = 0;
            limits::release(wrapper);
            unregister_mesh(s, slot);
            return State::waiting;
        }
        col_source = reinterpret_cast<uintptr_t>(s.col_blob.data());
    }
    const uintptr_t stream = stream_info(slot);
    mem::field<uintptr_t>(stream, 0) = our_entry;
    mem::field<uint32_t>(stream, off::kStreamingLinks) = 0xffffffff;
    mem::field<uint8_t>(stream, off::kStreamingFlags) = off::kStreamingGameNeeds;
    mem::field<uint8_t>(stream, off::kStreamingState) = off::kStreamingLoaded;
    mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(kSetEntry)(ours, our_entry);
    mem::at<uintptr_t>(kCollisionTarget) = ours;
    mem::fn<void(__fastcall*)(uintptr_t)>(kLoadCollision)(col_source);
    mem::at<uintptr_t>(kCollisionTarget) = 0;
    if (!mem::field<uintptr_t>(ours, off::kModelCollision)) {
        model_info(slot) = 0;
        mem::field<uintptr_t>(stream, 0) = 0;
        mem::field<uint8_t>(stream, off::kStreamingState) = 0;
        mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(kSetEntry)(ours, 0);
        uint8_t* effects = mem::field<uint8_t*>(ours, off::kModelEffectsList);
        if (effects) limits::release(effects);
        limits::release(wrapper);
        unregister_mesh(s, slot);
        s.col_blob.clear();
        SLOG("vehicle prototype: the collision could not be loaded");
        s.failed = true;
        return State::unavailable;
    }
    s.wrapper = wrapper;
    mem::fn<void(__fastcall*)(uintptr_t, uintptr_t, unsigned)>(kSetVehicle)(ours, reinterpret_cast<uintptr_t>(wrapper), slot);
    if (!mem::field<uintptr_t>(ours, off::kModelVehicleParts)) {
        model_info(slot) = 0;
        mem::fn<void(__fastcall*)(uintptr_t)>(kReleaseVehicle)(ours);
        const uintptr_t collision = mem::field<uintptr_t>(ours, off::kModelCollision);
        if (collision) mem::fn<void(__fastcall*)(uintptr_t)>(kFreeColModel)(collision);
        mem::field<uintptr_t>(ours, off::kModelCollision) = 0;
        mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(kSetEntry)(ours, 0);
        uint8_t* effects = mem::field<uint8_t*>(ours, off::kModelEffectsList);
        if (effects) limits::release(effects);
        limits::release(wrapper);
        unregister_mesh(s, slot);
        SLOG("vehicle prototype: the vehicle structure could not be made");
        s.failed = true;
        return State::unavailable;
    }
    model_info(slot) = ours;
    s.made = true;
    SLOG("vehicle prototype: model %d (slot %d) is ready with mesh %s and %s", def->external, slot,
         def->asset.c_str(), def->col3.empty() ? "collision from its base vehicle" : def->col3.c_str());
    return State::ready;
}

bool bind_handling(uintptr_t vehicle) {
    if (!vehicle) return false;
    const int slot = mem::field<int16_t>(vehicle, off::kEntityModel);
    const Definition* def = find_def(slot);
    ModelState* state = find_slot(slot);
    if (!def || !state || !state->made || mem::field<uintptr_t>(vehicle, 0) != mem::g_base + kAutomobileVtable)
        return false;
    const uintptr_t ours = reinterpret_cast<uintptr_t>(state->info);
    if (model_info(slot) != ours) return false;
    const auto index = static_cast<uint8_t>(mem::field<int16_t>(ours, 146));
    const uintptr_t source = mem::g_base + kHandlingTable + static_cast<uintptr_t>(index) * kHandlingSize;
    if (def->overrides.empty()) {
        const uintptr_t actual = mem::field<uintptr_t>(vehicle, off::kVehicleHandling);
        if (actual) SLOG("vehicle handling: model %d base bind handling_mass=%.3f vehicle_mass=%.3f base_mass=%.3f same_base=%d",
            def->external, mem::field<float>(actual, 4), mem::field<float>(vehicle, 196), mem::field<float>(source, 4), actual == source);
        return true;
    }
    if (mem::field<uintptr_t>(vehicle, off::kVehicleHandling) != source) return false;
    if (!state->handling_copied) {
        if (!make_handling(state->handling, source, def->overrides)) {
            SLOG("vehicle prototype: rejected unsafe handling for model %d", def->external);
            return false;
        }
        state->handling_copied = true;
    }
    const uintptr_t handling = reinterpret_cast<uintptr_t>(state->handling);
    mem::field<uintptr_t>(vehicle, off::kVehicleHandling) = handling;
    mem::field<float>(vehicle, 196) = mem::field<float>(handling, 4);
    mem::field<float>(vehicle, 200) = mem::field<float>(handling, 12);
    mem::field<float>(vehicle, 208) = mem::field<float>(handling, 16) * 0.0005f;
    mem::field<float>(vehicle, 216) = mem::field<float>(handling, 36);
    std::memcpy(reinterpret_cast<void*>(vehicle + 220), state->handling + 20, 12);
    mem::field<uint32_t>(vehicle, off::kVehicleFlags) = mem::field<uint32_t>(handling, 208);
    if (!ensure_suspension(vehicle)) return false;
    mem::fn<void(__fastcall*)(uintptr_t)>(kSetupSuspension)(vehicle);
    SLOG("vehicle handling: model %d bind handling_mass=%.3f vehicle_mass=%.3f base_mass=%.3f", def->external,
         mem::field<float>(handling, 4), mem::field<float>(vehicle, 196), mem::field<float>(source, 4));
    SLOG("vehicle prototype: model %d uses separate converted handling", def->external);
    return true;
}

bool ensure_suspension(uintptr_t vehicle) {
    if (!vehicle) return false;
    const int slot = mem::field<int16_t>(vehicle, off::kEntityModel);
    ModelState* state = find_slot(slot);
    if (!state) return false;
    ModelState& s = *state;
    const uintptr_t ours = reinterpret_cast<uintptr_t>(s.info);
    if (!s.made || !vehicle || model_info(slot) != ours || mem::field<uintptr_t>(vehicle, 0) != mem::g_base + kAutomobileVtable ||
        mem::field<int16_t>(vehicle, off::kEntityModel) != slot || !mem::field<uintptr_t>(vehicle, 1456)) return false;
    const uintptr_t collision = mem::fn<uintptr_t(__fastcall*)(uintptr_t)>(kVehicleCollision)(vehicle);
    const uintptr_t data = collision ? mem::field<uintptr_t>(collision, off::kCollisionData) : 0;
    if (!data) return false;
    if (!mem::field<uintptr_t>(data, 0x18)) {
        SLOG("vehicle prototype: initializing suspension lines for model %d, vehicle collision %p, model collision %p", slot,
             reinterpret_cast<void*>(collision), reinterpret_cast<void*>(mem::field<uintptr_t>(ours, off::kModelCollision)));
        mem::fn<void(__fastcall*)(uintptr_t)>(kSetupSuspension)(vehicle);
    }
    const bool ready = mem::field<uintptr_t>(data, 0x18) && mem::field<uint8_t>(data, 0x6) >= 4;
    if (!ready) SLOG("vehicle prototype: suspension lines are unavailable");
    return ready;
}

void release_if_unused(int slot) {
    ModelState* state = find_slot(slot);
    if (!state) return;
    ModelState& s = *state;
    if (!s.made) return;
    const uintptr_t ours = reinterpret_cast<uintptr_t>(s.info);
    const uintptr_t stream = stream_info(slot);
    const pool::Pool* vehicles = mem::at<pool::Pool*>(off::kVehiclePool);
    static ULONGLONG reported = 0;
    const ULONGLONG now = GetTickCount64();
    if (now - reported >= 5000) {
        reported = now;
        DLOG("vehicle prototype: release check pool %p info %d state %u links %#x refs %d wrapper %p picture %p", vehicles,
             model_info(slot) == ours, mem::field<uint8_t>(stream, off::kStreamingState),
             mem::field<uint32_t>(stream, off::kStreamingLinks), mem::field<int16_t>(ours, off::kModelRefs),
             s.wrapper, reinterpret_cast<void*>(mem::field<uintptr_t>(ours, off::kModelPicture)));
    }
    if (!vehicles || !vehicles->objects || !vehicles->flags || model_info(slot) != ours ||
        mem::field<uint8_t>(stream, off::kStreamingState) != off::kStreamingLoaded ||
        mem::field<uint32_t>(stream, off::kStreamingLinks) != 0xffffffff ||
        mem::field<int16_t>(ours, off::kModelRefs) != 0 || !s.wrapper) return;
    for (int32_t i = 0; i < vehicles->size; ++i) {
        if (vehicles->flags[i] & 0x80) continue;
        const uintptr_t vehicle = reinterpret_cast<uintptr_t>(vehicles->objects) + static_cast<uintptr_t>(i) * off::kVehicleSize;
        if (mem::field<int16_t>(vehicle, off::kEntityModel) == slot) {
            if (now == reported) DLOG("vehicle prototype: release waiting for game vehicle slot %d", i);
            return;
        }
    }
    const uintptr_t vtable = mem::field<uintptr_t>(ours, 0);
    const uintptr_t active_wrapper = mem::field<uintptr_t>(ours, off::kModelPicture);
    const uintptr_t original_wrapper = reinterpret_cast<uintptr_t>(s.wrapper);
    if (vtable != mem::g_base + kVehicleVtable || mem::field<uintptr_t>(vtable, 0x50) != mem::g_base + kReleaseVehicle ||
        !active_wrapper || mem::field<uintptr_t>(active_wrapper, 0) != mem::g_base + kWrapperVtable ||
        mem::field<uintptr_t>(active_wrapper, 0x18) != ours ||
        mem::field<uintptr_t>(original_wrapper, 0) != mem::g_base + kWrapperVtable ||
        mem::field<uintptr_t>(original_wrapper, 0x18) != ours) return;
    mem::fn<void(__fastcall*)(uintptr_t)>(kReleaseVehicle)(ours);
    const uintptr_t collision = mem::field<uintptr_t>(ours, off::kModelCollision);
    if (collision) mem::fn<void(__fastcall*)(uintptr_t)>(kFreeColModel)(collision);
    mem::field<uintptr_t>(ours, off::kModelCollision) = 0;
    mem::fn<void(__fastcall*)(uintptr_t, uintptr_t)>(kSetEntry)(ours, 0);
    uint8_t* effects = mem::field<uint8_t*>(ours, off::kModelEffectsList);
    if (effects) limits::release(effects);
    if (active_wrapper != original_wrapper) limits::release(reinterpret_cast<uint8_t*>(active_wrapper));
    limits::release(s.wrapper);
    unregister_mesh(s, slot);
    s.wrapper = nullptr;
    model_info(slot) = 0;
    mem::field<uintptr_t>(stream, 0) = 0;
    mem::field<uint32_t>(stream, off::kStreamingLinks) = 0xffffffff;
    mem::field<uint8_t>(stream, off::kStreamingFlags) = 0;
    mem::field<uint8_t>(stream, off::kStreamingState) = 0;
    std::memset(s.info, 0, sizeof(s.info));
    std::memset(s.entry, 0, sizeof(s.entry));
    std::memset(s.handling, 0, sizeof(s.handling));
    s.col_blob.clear();
    s.handling_copied = false;
    s.requested = false;
    s.failed = false;
    s.made = false;
    auto it = g_slots.find(slot);
    const int external = it == g_slots.end() ? slot : it->second;
    SLOG("vehicle prototype: unused model %d (slot %d) released", external, slot);
}

}  // namespace sampde::vehicleprototype
