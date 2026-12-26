// samp-de client: loaded into SanAndreas.exe as a version.dll proxy.

#include <windows.h>

#include <string>

#include "audio.h"
#include "config.h"
#include "crashlog.h"
#include "debuglog.h"
#include "game/boot.h"
#include "game/mapmark.h"
#include "hooks.h"
#include "langfiles.h"
#include "log.h"
#include "proxy_version.h"
#include "servertext.h"
#include "version.h"
#include "worldmod.h"
#include "ui/pointer.h"
#include "ui/previews.h"
#include "ui/router.h"

namespace {

DWORD g_main_thread = 0;
bool g_game_hooks_installed = false;
HMODULE g_exe = nullptr;
HMODULE g_self = nullptr;

using PeekMessageWFn = BOOL(WINAPI*)(LPMSG, HWND, UINT, UINT, UINT);
PeekMessageWFn o_peek_message = nullptr;

// UE4 runs its game loop on the main thread and pumps messages every frame,
// so this is our per-frame entry point on the game thread.
BOOL WINAPI hk_peek_message(LPMSG msg, HWND wnd, UINT filter_min, UINT filter_max, UINT remove) {
    if (GetCurrentThreadId() == g_main_thread) {
        if (!g_game_hooks_installed) {
            g_game_hooks_installed = true;
            SLOG("main: first message pump on the game thread, installing hooks");
            sampde::boot::install(g_exe, g_self);
        }
        sampde::boot::tick();
        sampde::pointer::take(sampde::router::wants_pointer());
        sampde::debuglog::tick();
    }
    const BOOL got = o_peek_message(msg, wnd, filter_min, filter_max, remove);
    if (got && (remove & PM_REMOVE) && GetCurrentThreadId() == g_main_thread) {
        if (sampde::router::handle_message(*msg)) msg->message = WM_NULL;  // taken by our UI, not for the game
        else sampde::mapmark::mend(*msg);
    }
    return got;
}

// Several copies of the game may run side by side for tests on one PC: each one takes the first free number,
// which gives it its own log and, unless the command line names it, its own player name.
int claim_instance_number() {
    constexpr int kMost = 9;
    for (int n = 1; n < kMost; ++n) {
        const std::wstring name = L"Local\\samp-de-instance-" + std::to_wstring(n);
        HANDLE mutex = CreateMutexW(nullptr, FALSE, name.c_str());
        if (!mutex) continue;
        if (GetLastError() != ERROR_ALREADY_EXISTS) return n;  // stays open until the process ends
        CloseHandle(mutex);
    }
    return kMost;
}

std::wstring module_dir(HMODULE module) {
    wchar_t path[MAX_PATH * 2];
    const DWORD len = GetModuleFileNameW(module, path, MAX_PATH * 2);
    std::wstring dir(path, len);
    const size_t slash = dir.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : dir.substr(0, slash);
}

void on_attach(HMODULE self) {
    g_self = self;
    const std::wstring dir = module_dir(self);
    const int instance = claim_instance_number();
    sampde::log::open((dir + (instance == 1 ? std::wstring(L"\\samp-de.log")
                                            : L"\\samp-de." + std::to_wstring(instance) + L".log"))
                          .c_str());
    // The launcher tells this client from other version.dll files by the text "samp-de client " in it: keep it.
    SLOG("samp-de client " SAMPDE_VERSION " (built " __DATE__ " " __TIME__ ")");
    if (instance > 1) SLOG("main: copy %d of the game on this PC", instance);

    if (!sampde::proxy_version_init()) SLOG("proxy: could not load the system version.dll");

    wchar_t exe_path[MAX_PATH * 2];
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH * 2);
    SLOG("exe: %s", sampde::log::utf8(exe_path).c_str());
    SLOG("cmdline: %s", sampde::log::utf8(GetCommandLineW()).c_str());

    sampde::load_config(dir, instance);
    sampde::text::use_code_page(static_cast<unsigned>(sampde::config().text_code_page));
    if (sampde::config().debug_log) {
        sampde::debuglog::open((dir + (instance == 1 ? std::wstring(L"\\samp-de.debug.log")
                                                     : L"\\samp-de." + std::to_wstring(instance) + L".debug.log"))
                                   .c_str());
        DLOG("samp-de client " SAMPDE_VERSION ", copy %d, %s", instance, sampde::log::utf8(GetCommandLineW()).c_str());
    }

    g_exe = GetModuleHandleW(nullptr);
    sampde::switch_world_mod(dir, sampde::config().online);
    if (!sampde::config().online) {
        SLOG("main: not started for a server (no launcher): the plain game, only the version.dll proxy is active");
        return;
    }
    if (!sampde::boot::is_supported_exe(g_exe)) {
        SLOG("main: unsupported game build, only the version.dll proxy is active");
        return;
    }

    sampde::crashlog::install(g_exe, self, dir);
    sampde::langfiles::start(dir);
    sampde::worldmod::prepare(g_exe, self, dir);
    const sampde::worldmod::Places game = sampde::worldmod::places(dir);
    sampde::previews::set_game(game.game, game.oodle);
    if (sampde::config().autostart && sampde::config().loading_screen) sampde::audio::install();  // before any sound
    g_main_thread = GetCurrentThreadId();
    if (sampde::hooks::patch_iat(g_exe, "USER32.dll", "PeekMessageW", reinterpret_cast<void*>(&hk_peek_message),
                                 reinterpret_cast<void**>(&o_peek_message))) {
        SLOG("main: PeekMessageW hooked, game thread %lu", g_main_thread);
        sampde::pointer::install(g_exe);
    } else {
        SLOG("main: PeekMessageW import not found, mod inactive");
    }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        on_attach(module);
    }
    return TRUE;
}
