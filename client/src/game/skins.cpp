#include "game/skins.h"

#include <cstring>
#include <iterator>

#include "game/memory.h"
#include "game/native.h"
#include "game/offsets.h"
#include "hooks.h"
#include "log.h"

namespace sampde::skins {
namespace {

constexpr int kFirstSpecial = 290;
constexpr const char* kSpecial[] = {"rose",   "paul",  "cesar",   "ogloc", "wuzimu",
                                    "torino", "jizzy", "maddogg", "cat",   "claude"};
static_assert(std::size(kSpecial) == 10);

using KeyFn = uint32_t(__fastcall*)(const char* name);

}  // namespace

void prepare() {
    static bool done = false;
    if (done) return;
    done = true;
    if (!hooks::check("CKeyGen::GetUppercaseKey", &mem::at<uint8_t>(off::kFnUppercaseKey), off::kSigUppercaseKey)) return;
    int named = 0;
    for (int i = 0; i < static_cast<int>(std::size(kSpecial)); ++i) {
        const int model = kFirstSpecial + i;
        if (!native::is_ped_model(model)) continue;
        const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8);
        char* name = &mem::field<char>(info, off::kModelName);
        // What load_special_character does, without loading it yet. Not while one of the story is in the slot.
        if (_strnicmp(name, "special", 7) != 0 || mem::field<int16_t>(info, off::kModelRefs) > 0) continue;
        mem::field<uint32_t>(info, off::kModelKey) = mem::fn<KeyFn>(off::kFnUppercaseKey)(kSpecial[i]);
        strcpy_s(name, 10, kSpecial[i]);  // "special01" was there
        ++named;
    }
    SLOG("skins: %d of the special characters have their names", named);
}

}  // namespace sampde::skins
