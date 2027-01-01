#include "game/boot.h"

#include <windows.h>
#include <intrin.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>

#include "audio.h"
#include "config.h"
#include "game/arrival.h"
#include "game/bridge.h"
#include "game/carriage.h"
#include "game/climbing.h"
#include "game/contact.h"
#include "game/crowd.h"
#include "game/driveby.h"
#include "game/damage.h"
#include "game/films.h"
#include "game/finescene.h"
#include "game/farsounds.h"
#include "game/outdoors.h"
#include "game/firstsight.h"
#include "game/footing.h"
#include "game/goggles.h"
#include "game/gamefiles.h"
#include "game/gametime.h"
#include "game/grass.h"
#include "game/heads.h"
#include "game/gunwalk.h"
#include "game/limits.h"
#include "game/links.h"
#include "game/mapactors.h"
#include "game/mapmark.h"
#include "game/memory.h"
#include "game/mounted.h"
#include "game/native.h"
#include "game/offsets.h"
#include "game/online.h"
#include "game/parachute.h"
#include "game/photos.h"
#include "game/pickups.h"
#include "game/playerinfo.h"
#include "game/pillion.h"
#include "game/acting.h"
#include "game/realload.h"
#include "game/remote.h"
#include "game/shots.h"
#include "game/sacamera.h"
#include "game/sakeys.h"
#include "game/seats.h"
#include "game/shapes.h"
#include "game/singleplayer.h"
#include "game/sky.h"
#include "game/socialclub.h"
#include "game/surfing.h"
#include "game/ue.h"
#include "game/vehicles.h"
#include "game/weaponswitch.h"
#include "game/vehicleprototype.h"
#include "game/worldmap.h"
#include "hooks.h"
#include "input.h"
#include "lang.h"
#include "langfiles.h"
#include "log.h"
#include "version.h"
#include "ui/assets.h"
#include "ui/chat.h"
#include "ui/loading.h"
#include "ui/overlay.h"
#include "ui/screenshot.h"

extern "C" IMAGE_DOS_HEADER __ImageBase;  // the client's own module

namespace sampde::boot {
namespace {

// UE4 FString: { TCHAR* Data; int32 Num (characters incl. terminator); int32 Max }
struct FString {
    const wchar_t* data;
    int32_t num;
    int32_t max;
};

uintptr_t g_base = 0;

template <typename T>
T& field(uintptr_t object, uintptr_t offset) {
    return *reinterpret_cast<T*>(object + offset);
}

template <typename Ret, typename... Args>
Ret vcall(uintptr_t object, uintptr_t slot, Args... args) {
    const uintptr_t vtable = *reinterpret_cast<uintptr_t*>(object);
    auto fn = *reinterpret_cast<Ret (**)(uintptr_t, Args...)>(vtable + slot);
    return fn(object, args...);
}

uintptr_t gameterface() { return *reinterpret_cast<uintptr_t*>(g_base + off::kGameInstance); }

struct State {
    bool disabled = false;  // set after an exception in tick(): stop touching the game
    uintptr_t gameterface = 0;
    uintptr_t main_ui = 0;
    uintptr_t intro = 0;
    uintptr_t stopped_intro = 0;
    uintptr_t world = 0;
    ULONGLONG world_checked_at = 0;
    bool flag_armed = false;
    bool flag_consumed = false;
    ULONGLONG ui_ready_since = 0;
    ULONGLONG ui_seen_at = 0;  // first time the frontend UI widget showed up
    bool bridge_ready = false;
    ULONGLONG scripts_resume_at = 0;  // after an exception among the scripts
    ULONGLONG first_failure_at = 0;
    int failures = 0;                 // since first_failure_at
    bool auto_pause_off = false;
    int focused = -1;
    std::atomic<bool> new_game_started{false};
    std::atomic<bool> scripts_running{false};
    ULONGLONG started_at = 0;  // when tick saw the new game started
};
State g;

// CText::Get: serves our chat lines for the script text keys SAMPC0..SAMPC9.
using TextGetFn = const wchar_t*(__fastcall*)(void* text, const char* key);
TextGetFn o_text_get = nullptr;
bool vehicle_name_call_verified = false;

const wchar_t* __fastcall hk_text_get(void* text, const char* key) {
    if (key) {
        if (vehicle_name_call_verified && reinterpret_cast<uintptr_t>(_ReturnAddress()) == g_base + 0x1186ef6)
            if (const wchar_t* name = vehicleprototype::display_name_for_key(key)) return name;
        if (const wchar_t* line = chat::text_for_key(key)) return line;
    }
    return o_text_get(text, key);
}

// ---------------------------------------------------------------------------
// Detours: mostly logging, so one test run shows the whole boot sequence.

using GameterfaceFn = void(__fastcall*)(uintptr_t gt);
GameterfaceFn o_start_intro = nullptr;
GameterfaceFn o_stop_intro = nullptr;
GameterfaceFn o_start_new_game = nullptr;

void __fastcall hk_start_intro(uintptr_t gt) {
    SLOG("game: StartIntroMovie");
    o_start_intro(gt);
}

void __fastcall hk_stop_intro(uintptr_t gt) {
    SLOG("game: StopIntroMovie");
    o_stop_intro(gt);
}

void __fastcall hk_start_new_game(uintptr_t gt) {
    g.new_game_started = true;
    loading::world_started();
    SLOG("game: StartNewGameFromMenu");
    o_start_new_game(gt);
    SLOG("game: StartNewGameFromMenu returned");
}

using UiLoadSlotFn = void(__fastcall*)(uintptr_t gt, uint8_t flag, int32_t slot);
UiLoadSlotFn o_ui_load_slot = nullptr;

void __fastcall hk_ui_load_slot(uintptr_t gt, uint8_t flag, int32_t slot) {
    SLOG("game: UI load slot (flag=%u slot=%d)", flag, slot);
    o_ui_load_slot(gt, flag, slot);
}

using LoadDataInSlotFn = bool(__fastcall*)(uintptr_t gt, int32_t slot);
LoadDataInSlotFn o_load_data_in_slot = nullptr;

// The native auto-start first tries to continue the latest save. A save holds the state of
// the story scripts, which does not fit the SA-MP script, so in SA-MP mode saves never load.
bool __fastcall hk_load_data_in_slot(uintptr_t gt, int32_t slot) {
    if (config().autostart) {
        SLOG("boot: refused to load save slot %d (saves are off in SA-MP mode)", slot);
        return false;
    }
    SLOG("game: LoadDataInSlot(%d)", slot);
    return o_load_data_in_slot(gt, slot);
}

using LaunchGameFn = void(__fastcall*)(uintptr_t context, const FString* game);
LaunchGameFn o_launch_game = nullptr;

void __fastcall hk_launch_game(uintptr_t context, const FString* game) {
    SLOG("game: LaunchGame(\"%s\")", game && game->data ? log::utf8(game->data).c_str() : "");
    o_launch_game(context, game);
}

using ScriptProcessFn = uintptr_t(__fastcall*)(uintptr_t script);
ScriptProcessFn o_script_process = nullptr;

// Script names seen so far, to log each one once.
uint64_t g_seen_scripts[64];
int g_seen_count = 0;

// One exception among the scripts: they rest for a second. Only when they fail all the time they stop for good: then
// nothing of the server is left but the chat.
constexpr int kFailuresAMinute = 30;

DWORD g_failed_code = 0;
uintptr_t g_failed_at = 0;

int note_failure(const EXCEPTION_POINTERS* e) {
    g_failed_code = e->ExceptionRecord->ExceptionCode;
    g_failed_at = reinterpret_cast<uintptr_t>(e->ExceptionRecord->ExceptionAddress);
    return EXCEPTION_EXECUTE_HANDLER;
}

// Where it failed, for the log: "exe+0x1221667 in command 09C7".
std::string failure_place() {
    char text[96];
    const uintptr_t exe = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(g_failed_at), &module);
    const uintptr_t base = reinterpret_cast<uintptr_t>(module);
    const char* where = base == exe ? "exe" : base && base == reinterpret_cast<uintptr_t>(&__ImageBase) ? "client" : "";
    if (*where) {
        snprintf(text, sizeof(text), "%s+%#llx", where, static_cast<unsigned long long>(g_failed_at - base));
    } else {
        snprintf(text, sizeof(text), "%#llx", static_cast<unsigned long long>(g_failed_at));
    }
    std::string place = text;
    if (const uint16_t opcode = native::take_running()) {
        snprintf(text, sizeof(text), " in command %04X", opcode);
        place += text;
    }
    return place;
}

void script_failed(DWORD code) {
    const ULONGLONG now = GetTickCount64();
    if (now - g.first_failure_at > 60000) {
        g.first_failure_at = now;
        g.failures = 0;
    }
    if (++g.failures >= kFailuresAMinute) {
        g.disabled = true;
        SLOG("boot: exception %#lx among the scripts (%s), %d in a minute: boot logic disabled", code,
             failure_place().c_str(), g.failures);
        return;
    }
    g.scripts_resume_at = now + 1000;
    if (g.failures < 5) {
        SLOG("boot: exception %#lx among the scripts (%s), they go on in a second", code, failure_place().c_str());
    } else {
        native::take_running();
    }
}

// Native script commands run here, in front of our MAIN script.
void script_tick() {
    if (g.disabled || !g.bridge_ready || GetTickCount64() < g.scripts_resume_at) return;
    __try {
        online::script_tick();
    } __except (note_failure(GetExceptionInformation())) {
        script_failed(g_failed_code);
    }
}

uintptr_t __fastcall hk_script_process(uintptr_t script) {
    uint64_t name = 0;
    memcpy(&name, reinterpret_cast<const void*>(script + off::kScriptName), sizeof(name));
    bool seen = false;
    for (int i = 0; i < g_seen_count; ++i) {
        if (g_seen_scripts[i] == name) {
            seen = true;
            break;
        }
    }
    if (!seen && g_seen_count < 64) {
        g_seen_scripts[g_seen_count++] = name;
        char text[9] = {};
        memcpy(text, &name, 8);
        if (!g.scripts_running.exchange(true)) SLOG("game: scripts are running, the game has started");
        SLOG("game: script '%s' started", text);
    }
    if (memcmp(&name, "main", 5) == 0) script_tick();
    return o_script_process(script);
}

// ---------------------------------------------------------------------------

// A server does not wait for a paused player: keep the game running in the background.
void disable_auto_pause() {
    const uintptr_t cvar = *reinterpret_cast<uintptr_t*>(g_base + off::kCvarStopAutoPause);
    if (!cvar || *reinterpret_cast<uintptr_t*>(cvar) != g_base + off::kCvarBoolVtable) return;
    field<uint8_t>(cvar, off::kCvarBoolValue) = 1;
    field<uint8_t>(cvar, off::kCvarBoolValue + 1) = 1;
    if (!g.auto_pause_off) SLOG("boot: pause on focus loss is off");
    g.auto_pause_off = true;
}

void log_focus() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    const int focused = pid == GetCurrentProcessId();
    if (focused != g.focused) SLOG("boot: the game window %s focus", focused ? "has" : "lost");
    g.focused = focused;
}

// What the game calls the languages of its menu, in the engine (0xb20110). Until it does, the engine is in that of
// Windows, "en-US" say.
constexpr const char* kLanguages[] = {"en", "fr", "de", "it", "es", "ru", "ja", "ko", "zh-Hans", "zh-Hant", "pt-BR", "es-MX", "pl"};

void follow_language(ULONGLONG now) {
    static ULONGLONG next = 0;
    if (now < next) return;
    next = now + 1000;  // the player may change it in the menu, or save a file of texts
    const std::string tag = ue::language();
    if (std::find(std::begin(kLanguages), std::end(kLanguages), tag) != std::end(kLanguages)) langfiles::game_says(tag);
    langfiles::look();
}

// SA-MP's first lines in the chat. Before anything of the server's, but not before the game's language is known.
void greet() {
    static bool done = false;
    if (std::exchange(done, true)) return;
    const Config& cfg = config();
    chat::say(lang::tr(lang::Id::net_started, {{"version", SAMPDE_VERSION}}));
    chat::say(lang::tr(lang::Id::net_connecting, {{"server", cfg.host + ":" + std::to_string(cfg.port)}}));
}

void tick_body() {
    const uintptr_t gt = gameterface();
    if (gt != g.gameterface) {
        g.gameterface = gt;
        const uintptr_t vtable = gt ? *reinterpret_cast<uintptr_t*>(gt) - g_base : 0;
        SLOG("boot: Gameterface %p (vtable rva %#llx%s)", reinterpret_cast<void*>(gt),
             static_cast<unsigned long long>(vtable),
             !gt || vtable == off::kGameterfaceVtable ? "" : ", UNEXPECTED class");
    }
    if (!gt) return;
    loading::engine_ready();

    const Config& cfg = config();
    const ULONGLONG now = GetTickCount64();
    follow_language(now);

    // The game's own "launch straight into the game" path: once the legal screens are
    // done, Tick sees this flag and calls StartNewGameFromMenu instead of showing the menu.
    if (cfg.autostart && !g.flag_armed) {
        field<uint8_t>(gt, off::kGtAutoStartGame) = 1;
        g.flag_armed = true;
        SLOG("boot: auto-start armed");
    }
    if (g.flag_armed && !g.flag_consumed && field<uint8_t>(gt, off::kGtAutoStartGame) == 0) {
        g.flag_consumed = true;
        SLOG("boot: the game took the auto-start flag");
    }

    const uintptr_t intro = field<uintptr_t>(gt, off::kGtIntroWidget);
    if (intro != g.intro) {
        g.intro = intro;
        SLOG("boot: intro widget -> %p", reinterpret_cast<void*>(intro));
    }
    if (cfg.skip_intro && intro && intro != g.stopped_intro) {
        g.stopped_intro = intro;
        SLOG("boot: skipping the intro movie");
        reinterpret_cast<GameterfaceFn>(g_base + off::kFnStopIntroMovie)(gt);
    }

    const uintptr_t ui = field<uintptr_t>(gt, off::kGtMainUi);
    if (ui != g.main_ui) {
        g.main_ui = ui;
        SLOG("boot: main UI widget -> %p", reinterpret_cast<void*>(ui));
    }
    if (ui && !g.ui_seen_at) g.ui_seen_at = now;

    // Fast start: the native auto-start waits for the legal screens and the logo animation
    // and passes through the main menu (~10 s). Start the new game as soon as the frontend
    // exists instead; StartNewGameFromMenu tears the frontend down itself.
    if (cfg.autostart && cfg.fast_start_ms >= 0 && g.flag_armed && !g.flag_consumed && !g.new_game_started &&
        g.ui_seen_at && ui && now - g.ui_seen_at >= static_cast<ULONGLONG>(cfg.fast_start_ms)) {
        SLOG("boot: fast start, %llu ms after the frontend appeared", static_cast<unsigned long long>(now - g.ui_seen_at));
        field<uint8_t>(gt, off::kGtAutoStartGame) = 0;
        g.flag_consumed = true;
        vcall<void>(gt, off::kVtStartNewGameFromMenu);
    }

    if (now - g.world_checked_at >= 250) {
        g.world_checked_at = now;
        const uintptr_t world = vcall<uintptr_t>(gt, off::kVtGetWorld);
        if (world != g.world) {
            g.world = world;
            SLOG("boot: world -> %p", reinterpret_cast<void*>(world));
        }
        if (!cfg.pause_on_focus_loss) disable_auto_pause();
        log_focus();
    }

    // Fallback: if the native auto-start never fires, start a new game ourselves once the
    // frontend has been up (UI present, no intro) for autostart_fallback_ms.
    if (ui && !field<uintptr_t>(gt, off::kGtIntroWidget)) {
        if (!g.ui_ready_since) g.ui_ready_since = now;
    } else {
        g.ui_ready_since = 0;
    }
    if (cfg.autostart && cfg.autostart_fallback_ms > 0 && g.flag_armed && !g.flag_consumed && !g.new_game_started &&
        g.ui_ready_since && now - g.ui_ready_since >= static_cast<ULONGLONG>(cfg.autostart_fallback_ms)) {
        SLOG("boot: the native auto-start did not fire in %d ms, starting a new game directly",
             cfg.autostart_fallback_ms);
        field<uint8_t>(gt, off::kGtAutoStartGame) = 0;
        g.flag_consumed = true;
        vcall<void>(gt, off::kVtStartNewGameFromMenu);
    }

    if (g.new_game_started && !g.started_at) g.started_at = now;
    films::tick(now, g.started_at);

    // Our MAIN script: keep the chat colours in its globals.
    const bool bridge_ready = bridge::ready();
    if (bridge_ready != g.bridge_ready) {
        g.bridge_ready = bridge_ready;
        SLOG("boot: SA-MP script bridge %s (state %d)", bridge_ready ? "ready" : "lost",
             bridge_ready ? bridge::get(bridge::kState) : 0);
    }
    // Not over the frontend, the pause menu or our loading screen.
    overlay::set_hud_visible(ui == 0 && loading::finished());
    mapmark::update(ui != 0 && online::in_session());
    if (bridge_ready) {
        loading::script_ready();
        chat::sync_colours();
        greet();
        online::tick();
    }
}

}  // namespace

bool is_supported_exe(HMODULE exe) {
    auto* base = reinterpret_cast<const uint8_t*>(exe);
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const bool ok = nt->FileHeader.TimeDateStamp == off::kExeTimeDateStamp &&
                    nt->OptionalHeader.SizeOfImage == off::kExeSizeOfImage;
    SLOG("exe: TimeDateStamp=%#lx SizeOfImage=%#lx -> %s", nt->FileHeader.TimeDateStamp,
         nt->OptionalHeader.SizeOfImage, ok ? "supported" : "UNSUPPORTED");
    return ok;
}

void install(HMODULE exe, HMODULE self) {
    g_base = reinterpret_cast<uintptr_t>(exe);
    mem::g_base = g_base;
    bridge::init(g_base);
    const Config& cfg = config();

    if (!hooks::init()) return;
    const hooks::Together together;
    assets::set_reader(&gamefiles::content);
    if (cfg.autostart && cfg.loading_screen) loading::enable();  // the sound is off since the start, see dllmain
    overlay::install(self);
    online::install_exit_hooks();
    auto at = [](uintptr_t rva) { return reinterpret_cast<void*>(g_base + rva); };
    vehicle_name_call_verified = hooks::check("vehicle name call", at(0x1186ee0),
        "48 0F BF 40 3A 48 8B 94 C7 E0 2F 24 05 48 83 C2 7A E8 DA 20 1F 00");
    hooks::attach("CText::Get", at(off::kFnTextGet), off::kSigTextGet, reinterpret_cast<void*>(&hk_text_get),
                  reinterpret_cast<void**>(&o_text_get));
    hooks::attach("StartIntroMovie", at(off::kFnStartIntroMovie), off::kSigStartIntroMovie,
                  reinterpret_cast<void*>(&hk_start_intro), reinterpret_cast<void**>(&o_start_intro));
    hooks::attach("StopIntroMovie", at(off::kFnStopIntroMovie), off::kSigStopIntroMovie,
                  reinterpret_cast<void*>(&hk_stop_intro), reinterpret_cast<void**>(&o_stop_intro));
    hooks::attach("StartNewGameFromMenu", at(off::kFnStartNewGameFromMenu), off::kSigStartNewGameFromMenu,
                  reinterpret_cast<void*>(&hk_start_new_game), reinterpret_cast<void**>(&o_start_new_game));
    hooks::attach("UiLoadSlot", at(off::kFnUiLoadSlot), off::kSigUiLoadSlot,
                  reinterpret_cast<void*>(&hk_ui_load_slot), reinterpret_cast<void**>(&o_ui_load_slot));
    hooks::attach("LoadDataInSlot", at(off::kFnLoadDataInSlot), off::kSigLoadDataInSlot,
                  reinterpret_cast<void*>(&hk_load_data_in_slot), reinterpret_cast<void**>(&o_load_data_in_slot));
    hooks::attach("LaunchGame", at(off::kFnLaunchGame), off::kSigLaunchGame,
                  reinterpret_cast<void*>(&hk_launch_game), reinterpret_cast<void**>(&o_launch_game));
    hooks::attach("CRunningScript::Process", at(off::kFnRunningScriptProcess), off::kSigRunningScriptProcess,
                  reinterpret_cast<void*>(&hk_script_process), reinterpret_cast<void**>(&o_script_process));
    socialclub::install();
    links::install();
    limits::install();
    gametime::install();
    shapes::install();
    worldmap::install();
    arrival::install();
    singleplayer::remove();
    remote::install();
    carriage::install(&remote::running_keys, [] { return input::extra_keys(true); });
    mounted::install(&remote::running_driver);
    pillion::install();
    driveby::install();
    acting::install();
    parachute::install();
    shots::install();
    photos::install();
    gunwalk::install();
    weaponswitch::install();
    pickups::install();
    vehicles::install();
    crowd::install();
    contact::install();
    surfing::install();
    farsounds::install();
    outdoors::install();
    seats::install();
    footing::install();
    damage::install();
    heads::install();
    goggles::install();
    realload::install();
    climbing::install();
    playerinfo::install();
    firstsight::install();
    sky::install();
    mapactors::install();
    grass::install();
    sacamera::install();
    sakeys::install();
    screenshot::set_finer(&finescene::set);
}

void tick() {
    static bool busy = false;  // game calls below may pump messages and re-enter
    if (busy || g.disabled || !g_base) return;
    busy = true;
    __try {
        tick_body();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g.disabled = true;
        SLOG("boot: exception %#lx in tick, boot logic disabled", GetExceptionCode());
    }
    busy = false;
}

}  // namespace sampde::boot
