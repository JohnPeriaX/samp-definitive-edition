#include "game/modeltable.h"

#include <windows.h>

#include <string>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/pakindex.h"
#include "game/ue.h"
#include "log.h"

namespace sampde::modeltable {
namespace {

using mem::field;

constexpr int kWheel = 1082;  // wheel_gn1
constexpr int kModels = 20000, kPerStep = 1000;
const std::string kWithBones = "/Game/SanAndreas/GameData/Blueprints/BP_GTASA_UpgradePart.BP_GTASA_UpgradePart_C";

struct Soft {  // TSoftClassPtr, TSoftObjectPtr
    int32_t index, serial;  // of what it leads to, if that was found
    int32_t looked_at, pad;
    ue::Name path;
    uintptr_t inside[2];  // FString: a part of that object

    void set(const ue::Name& to) {
        index = -1;
        serial = looked_at = 0;
        path = to;
    }
};
static_assert(sizeof(Soft) == 0x28);

uintptr_t info_of(int model) { return mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8); }

// The table's entry of a model, 0 = it has none (one of SA-MP's own has another model's).
uintptr_t entry_of(uintptr_t info, int model) {
    const uintptr_t entry = info ? field<uintptr_t>(info, off::kModelEntry) : 0;
    return entry && field<int32_t>(entry, off::kEntryModel) == model ? entry : 0;
}

int g_next = 0, g_found = 0;  // of the meshes
bool g_wheel = false;

int find_some(int count) {
    int found = 0;
    __try {
        for (; g_next < kModels && count > 0; ++g_next, --count) found += find_mesh(info_of(g_next), g_next) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        SLOG("models: exception %#lx at model %d, no more meshes are looked for", GetExceptionCode(), g_next);
        g_next = kModels;
    }
    return found;
}

}  // namespace

// Without a class of its own a model is shown by the kind of its mesh, as the other wheels are.
bool make_plain(uintptr_t info, int model) {
    const uintptr_t entry = entry_of(info, model);
    if (!entry) return false;
    Soft& cls = field<Soft>(entry, off::kEntryClass);
    if (!cls.path.index || ue::name_text(cls.path.index) != kWithBones) return false;
    cls.set({});
    return true;
}

bool find_mesh(uintptr_t info, int model) {
    const uintptr_t entry = entry_of(info, model);
    if (!entry) return false;
    Soft& mesh = field<Soft>(entry, off::kEntryMesh);
    if (!mesh.path.index) return false;
    const std::string there = pakindex::moved(ue::name_text(mesh.path.index));
    ue::Name name;
    if (there.empty() || !ue::make_name(there, name)) return false;
    mesh.set(name);
    return true;
}

bool mend() {
    __try {
        const uintptr_t info = info_of(kWheel);
        if (!g_wheel) {
            if (!info || !field<uintptr_t>(info, off::kModelEntry)) return false;  // the table is not read yet
            g_wheel = true;
            const bool done = make_plain(info, kWheel);
            SLOG("models: the wheel %d %s", kWheel, done ? "is shown as the other wheels" : "is as it should be");
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        SLOG("models: exception %#lx, the wheel %d stays as it is", GetExceptionCode(), kWheel);
    }
    if (!pakindex::ready()) return false;
    g_found += find_some(kPerStep);
    if (g_next < kModels) return false;
    SLOG("models: the meshes of %d are in another folder than the game's table says", g_found);
    return true;
}

}  // namespace sampde::modeltable
