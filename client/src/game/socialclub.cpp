#include "game/socialclub.h"

#include <windows.h>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"
#include "log.h"

namespace sampde::socialclub {
namespace {

using MayInputFn = bool(__fastcall*)(uintptr_t game, bool quiet);
MayInputFn o_may_input = nullptr;
Patience g_patience;
bool g_told = false;

// `quiet` is how the game itself asks once a second: the same answer without the window.
bool __fastcall hk_may_input(uintptr_t game, bool quiet) {
    if (quiet) return o_may_input(game, true);
    const bool may = o_may_input(game, true);
    if (may) return true;
    if (!g_told) SLOG("social club: input waits for the sign-in");
    g_told = true;
    return g_patience.over(GetTickCount64()) ? o_may_input(game, false) : false;
}

}  // namespace

bool install() {
    return hooks::attach("input before the sign-in", &mem::at<uint8_t>(off::kFnMayInput), off::kSigMayInput,
                         reinterpret_cast<void*>(&hk_may_input), reinterpret_cast<void**>(&o_may_input));
}

}  // namespace sampde::socialclub
