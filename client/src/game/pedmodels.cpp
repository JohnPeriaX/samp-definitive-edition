#include "game/pedmodels.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"
#include "log.h"

namespace sampde::pedmodels {
namespace {

using LoadPedFn = int(__fastcall*)(const char* line);

constexpr int kMost = 32;
alignas(16) uint8_t g_models[kMost][off::kPedModelSize];
int g_made = 0;

// The game asks for a body by the model's id in its table, and by the model's name only for 290..319: their entries of
// the table are empty. So are those of the ids added here: from now on every empty entry up to 319 goes by the name.
bool bodies_by_name() {
    static const bool done =
        hooks::check("LoadPedObject", &mem::at<uint8_t>(off::kFnLoadPed), off::kSigLoadPed) &&
        hooks::patch("bodies by name", &mem::at<uint8_t>(off::kBodyByName), off::kSigBodyByName, off::kBodyByNameUpTo319,
                     sizeof(off::kBodyByNameUpTo319));
    return done;
}

}  // namespace

bool add(int model, const char* name, const char* walk) {
    if (model < 1 || model > 319 || g_made >= kMost || !bodies_by_name()) return false;
    const uint8_t* streamed = &mem::at<uint8_t>(off::kStreamed + static_cast<uintptr_t>(model) * off::kStreamedSize);
    if (streamed[off::kStreamedState] != 0) return false;  // something is loaded under this id
    int32_t& count = mem::at<int32_t>(off::kPedModelCount);
    if (count < 1 || count >= off::kPedModelMost) return false;

    // The game's own loader puts a model in the next free place of its store, which has two left. The model moves to
    // memory of ours and the place is free again: a model holds no pointer to itself.
    uintptr_t& info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8);
    const uintptr_t before = info;
    const uintptr_t place = mem::g_base + off::kPedModels + static_cast<uintptr_t>(count) * off::kPedModelSize;
    const int32_t in_use = count;
    char line[160];
    // As peds.ide has the special characters; the game reads its lines with spaces for the commas.
    sprintf_s(line, "%d %s generic CIVMALE STAT_STD_MISSION %s 1FFF 0 null 9 9 PED_TYPE_SPC 0 0", model, name, walk);
    mem::fn<LoadPedFn>(off::kFnLoadPed)(line);
    count = in_use;
    if (info != place) {
        SLOG("pedmodels: the game did not make %d (%s)", model, name);
        info = before;
        return false;
    }
    uint8_t* ours = g_models[g_made++];
    memcpy(ours, reinterpret_cast<const void*>(place), off::kPedModelSize);
    info = reinterpret_cast<uintptr_t>(ours);
    return true;
}

}  // namespace sampde::pedmodels
