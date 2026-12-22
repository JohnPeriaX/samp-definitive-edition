#include "game/shapes.h"

#include <windows.h>

#include <iterator>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"

namespace sampde::shapes {
namespace {

// Of the 187 those that are no part of the land and whose shape is another one than SA's.
constexpr const wchar_t* kOriginals[] = {
    L"med_office_desk_1.col", L"casket_law.col",     L"packing_carates1.col", L"ab_mafcaslaund.col",
    L"budha_whel1b.col",      L"budha_whel02b.col",  L"budha_whel03b.col",    L"bigsprunkpole.col",
    L"hubridge_smash.col",    L"lm_stripbar.col",    L"mafcasloadbay01.col",
};

// The archive's files: 0x20 bytes each, a name (FString) and the bytes (TArray). The game takes one without bytes for
// none.
struct File {
    const wchar_t* name;
    int32_t length, room;
    const uint8_t* data;
    int32_t size, space;
};
static_assert(sizeof(File) == 0x20);

using LoadFn = bool(__fastcall*)(const uint8_t* data, int32_t size, uint8_t slot);
LoadFn o_load = nullptr, o_load_first = nullptr;
bool g_done = false;

// The archives are there before the first shapes are read.
void look() {
    if (g_done) return;
    __try {
        const uintptr_t instance = mem::at<uintptr_t>(off::kGameInstance);
        if (!instance) return;
        const auto* archives = mem::field<const uintptr_t*>(instance, off::kArchives);
        const int32_t count = mem::field<int32_t>(instance, off::kArchives + 8);
        if (!archives || count <= 0) return;
        g_done = true;
        for (int32_t i = 0; i < count; ++i) {
            if (!archives[i] || ue::name_of(archives[i]) != "vgd-overrides") continue;
            SLOG("shapes: %d of %zu things collide as in the original", keep_originals(archives[i]), std::size(kOriginals));
            return;
        }
        SLOG("shapes: no replacements among %d archives", count);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_done = true;
        SLOG("shapes: exception %#lx, the game's shapes stay", GetExceptionCode());
    }
}

bool __fastcall hk_load(const uint8_t* data, int32_t size, uint8_t slot) {
    look();
    return o_load(data, size, slot);
}

bool __fastcall hk_load_first(const uint8_t* data, int32_t size, uint8_t slot) {
    look();
    return o_load_first(data, size, slot);
}

}  // namespace

int keep_originals(uintptr_t archive) {
    auto* files = mem::field<File*>(archive, off::kArchiveFiles);
    const int32_t count = mem::field<int32_t>(archive, off::kArchiveFiles + 8);
    int kept = 0;
    for (int32_t i = 0; files && i < count; ++i) {
        File& f = files[i];
        if (!f.name || f.length <= 0 || f.size <= 0) continue;
        for (const wchar_t* name : kOriginals) {
            if (_wcsicmp(f.name, name) != 0) continue;
            f.size = 0;
            ++kept;
        }
    }
    return kept;
}

bool install() {
    return hooks::attach("collision shapes", &mem::at<uint8_t>(off::kFnLoadShapes), off::kSigLoadShapes,
                         reinterpret_cast<void*>(&hk_load), reinterpret_cast<void**>(&o_load)) &&
           hooks::attach("collision shapes, the first time", &mem::at<uint8_t>(off::kFnLoadShapesFirst),
                         off::kSigLoadShapesFirst, reinterpret_cast<void*>(&hk_load_first),
                         reinterpret_cast<void**>(&o_load_first));
}

}  // namespace sampde::shapes
