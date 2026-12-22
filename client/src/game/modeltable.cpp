#include "game/modeltable.h"

#include <windows.h>

#include <string>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "log.h"

namespace sampde::modeltable {
namespace {

using mem::field;

constexpr int kWheel = 1082;  // wheel_gn1
const std::string kWithBones = "/Game/SanAndreas/GameData/Blueprints/BP_GTASA_UpgradePart.BP_GTASA_UpgradePart_C";

struct SoftClass {  // TSoftClassPtr
    int32_t index, serial;  // of the class, if it was found
    int32_t looked_at, pad;
    int32_t path, number;  // FName
    uintptr_t inside[2];   // FString: a part of that object
};
static_assert(sizeof(SoftClass) == 0x28);

}  // namespace

// Without a class of its own a model is shown by the kind of its mesh, as the other wheels are.
bool make_plain(uintptr_t info, int model) {
    const uintptr_t entry = info ? field<uintptr_t>(info, off::kModelEntry) : 0;
    if (!entry || field<int32_t>(entry, off::kEntryModel) != model) return false;
    SoftClass& cls = field<SoftClass>(entry, off::kEntryClass);
    if (!cls.path || ue::name_text(cls.path) != kWithBones) return false;
    cls.index = -1;
    cls.serial = cls.looked_at = cls.path = cls.number = 0;
    return true;
}

bool mend() {
    __try {
        const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + kWheel * 8);
        if (!info || !field<uintptr_t>(info, off::kModelEntry)) return false;  // the table is not read yet
        const bool done = make_plain(info, kWheel);
        SLOG("models: the wheel %d %s", kWheel, done ? "is shown as the other wheels" : "is as it should be");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        SLOG("models: exception %#lx, the wheel %d stays as it is", GetExceptionCode(), kWheel);
    }
    return true;
}

}  // namespace sampde::modeltable
