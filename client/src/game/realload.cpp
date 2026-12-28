#include "game/realload.h"

#include <windows.h>

#include <algorithm>
#include <string>
#include <unordered_map>
#include <vector>

#include "debuglog.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"

namespace sampde::realload {
namespace {

using mem::at;
using mem::field;

constexpr int kModels = 20000;
constexpr size_t kMostMissed = 64;                    // between two turns
constexpr ULONGLONG kAgainMs = 5000, kLaterMs = 60000;  // one that does not come is asked for again
constexpr int kQuickTries = 3, kMostTold = 60;

using RequestFn = void(__fastcall*)(int32_t model, int32_t flags, bool with_the_map);
using RemoveFn = void(__fastcall*)(int32_t model);

bool g_ready = false;
std::vector<int> g_missed;

struct Asked {
    ULONGLONG at = 0;
    int times = 0;
    bool waits = false;
};
std::unordered_map<int, Asked> g_asked;
int g_waiting = 0, g_told = 0;

uintptr_t info_of(int model) { return at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8); }

// What the game makes an object's actor of, in its line of the game's table: a class, or else the mesh. 0: the line is
// of another model (SA-MP's own models have borrowed one), or it names nothing.
uintptr_t shown_by(int model) {
    const uintptr_t info = info_of(model), entry = info ? field<uintptr_t>(info, off::kModelEntry) : 0;
    if (!entry || field<int32_t>(entry, off::kEntryModel) != model) return 0;
    for (const uintptr_t asset : {entry + off::kEntryClass, entry + off::kEntryMesh})
        if (field<uint64_t>(asset, off::kAssetPath)) return asset;
    return 0;
}

bool called_loaded(int model) {
    const uintptr_t stream = off::kStreamingInfos + static_cast<uintptr_t>(model) * off::kStreamingInfoSize;
    return at<uint8_t>(stream + off::kStreamingState) == off::kStreamingLoaded;
}

// It goes, and is asked for as a script does: read from the files, and held as long as the game has a use for it.
bool load(int model) {
    __try {
        mem::fn<RemoveFn>(off::kFnRemoveModel)(model);
        mem::fn<RequestFn>(off::kFnRequestModel)(model, off::kStreamingKeep, false);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void look_after_asked(ULONGLONG now) {
    for (auto& [model, asked] : g_asked) {
        if (!asked.waits) continue;
        const uintptr_t asset = shown_by(model);
        const bool there = asset && ue::pointed_at(asset);
        if (!there && now - asked.at < kAgainMs) continue;
        asked.waits = false;
        --g_waiting;
        DLOG("realload: model %d %s after %llu ms", model, there ? "is there" : "has not come", now - asked.at);
    }
}

}  // namespace

bool install() {
    g_ready = hooks::check("CStreaming::RequestModel", &at<uint8_t>(off::kFnRequestModel), off::kSigRequestModel) &&
              hooks::check("CStreaming::RemoveModel", &at<uint8_t>(off::kFnRemoveModel), off::kSigRemoveModel);
    return g_ready;
}

void missed(uintptr_t object) {
    if (!g_ready || g_missed.size() >= kMostMissed || (field<uint32_t>(object, off::kEntityFlags2) & off::kEntityFromMap)) return;
    const int model = field<int16_t>(object, off::kEntityModel);
    if (model < 0 || model >= kModels || !called_loaded(model)) return;
    if (std::find(g_missed.begin(), g_missed.end(), model) == g_missed.end()) g_missed.push_back(model);
}

void update() {
    const ULONGLONG now = GetTickCount64();
    if (g_waiting) look_after_asked(now);
    if (g_missed.empty() || !g_ready) return;
    std::vector<int> missed;
    missed.swap(g_missed);
    for (const int model : missed) {
        // The game has just looked for it by its name: what its pointer does not lead to is not in memory.
        const uintptr_t asset = called_loaded(model) ? shown_by(model) : 0;
        if (!asset || ue::pointed_at(asset)) continue;
        Asked& asked = g_asked[model];
        if (asked.times && now - asked.at < (asked.times < kQuickTries ? kAgainMs : kLaterMs)) continue;
        if (!load(model)) {
            g_ready = false;
            SLOG("realload: loading model %d failed: no more of this", model);
            return;
        }
        asked.at = now;
        ++asked.times;
        if (!asked.waits) ++g_waiting;
        asked.waits = true;
        if (g_told < kMostTold && ++g_told) {
            const char* name = &field<char>(info_of(model), off::kModelName);
            SLOG("realload: model %d (%.*s) was only called loaded, an object of it could not be seen: loaded now%s", model,
                 static_cast<int>(strnlen(name, off::kModelNameSize)), name, asked.times > 1 ? " again" : "");
        }
    }
}

}  // namespace sampde::realload
