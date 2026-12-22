#include "game/skins.h"

#include <cstring>
#include <map>
#include <set>

#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/pakindex.h"
#include "game/pedmodels.h"
#include "hooks.h"
#include "log.h"
#include "skinlist.h"

namespace sampde::skins {
namespace {

using KeyFn = uint32_t(__fastcall*)(const char* name);

// Peds of this build without a body, for the time before the pak index is read.
constexpr const char* kNoBody[] = {"dsher", "bb", "suzie", "claude"};

std::set<int> g_failed;
std::map<int, bool> g_body;  // known answers of has_body, once the pak index is read
std::set<int> g_told;

bool has_body(int model) {
    if (model == 0) return true;  // CJ: dressed by the clothes code, there is no mesh of its own
    const auto known = g_body.find(model);
    if (known != g_body.end()) return known->second;
    const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8);
    if (!info) return false;
    char name[off::kModelNameSize + 1] = {};
    memcpy(name, &mem::field<char>(info, off::kModelName), off::kModelNameSize);
    if (!pakindex::ready()) {
        if (_strnicmp(name, "special", 7) == 0) return false;
        for (const char* none : kNoBody)
            if (_stricmp(name, none) == 0) return false;
        return true;
    }
    const bool body = pakindex::has_mesh(name);
    g_body[model] = body;
    if (!body) SLOG("skins: skin %d (%s) has no body in this game", model, name);
    return body;
}

}  // namespace

void prepare() {
    static bool done = false;
    if (done) return;
    done = true;
    int made = 0;
    for (const skinlist::Skin& skin : skinlist::kStory) {
        if (skin.id >= skinlist::kFirstSlot || skinlist::like(skin.id) >= 0 || native::is_ped_model(skin.id)) continue;
        if (pedmodels::add(skin.id, skin.name, skin.walk)) ++made;
    }
    SLOG("skins: %d characters of the story have a model of their own", made);

    if (!hooks::check("CKeyGen::GetUppercaseKey", &mem::at<uint8_t>(off::kFnUppercaseKey), off::kSigUppercaseKey)) return;
    int named = 0;
    for (const skinlist::Skin& skin : skinlist::kStory) {
        if (skin.id < skinlist::kFirstSlot || !native::is_ped_model(skin.id)) continue;
        const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(skin.id) * 8);
        char* name = &mem::field<char>(info, off::kModelName);
        // What load_special_character does, without loading it yet. Not while one of the story is in the slot.
        if (_strnicmp(name, "special", 7) != 0 || mem::field<int16_t>(info, off::kModelRefs) > 0) continue;
        mem::field<uint32_t>(info, off::kModelKey) = mem::fn<KeyFn>(off::kFnUppercaseKey)(skin.name);
        strcpy_s(name, 10, skin.name);  // "special01" was there
        ++named;
    }
    SLOG("skins: %d of the special characters have their names", named);
}

bool usable(int model) { return native::is_ped_model(model) && !g_failed.count(model) && has_body(model); }

int shown(int model) {
    if (usable(model)) return model;
    const int like = skinlist::like(model);
    const int other = like >= 0 && usable(like) ? like : -1;
    if (g_told.insert(model).second) {
        if (other >= 0) {
            SLOG("skins: skin %d is not in this game: shown as %d", model, other);
        } else {
            SLOG("skins: skin %d is not in this game", model);
        }
    }
    return other;
}

void failed(int model) {
    if (g_failed.insert(model).second) SLOG("skins: the game failed to put on skin %d: it is not used again", model);
}

}  // namespace sampde::skins
