#include "game/sky.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <random>

#include "game/memory.h"
#include "game/oddsky.h"
#include "game/offsets.h"
#include "hooks.h"
#include "log.h"

namespace sampde::sky {
namespace {

using mem::at;

bool g_begun = false;
bool g_runs = false;
int g_hour = 12, g_minute = 0, g_weather = 1;
bool g_new_time = false, g_new_weather = false;  // while the clock runs they are put once

uint8_t& hours() { return at<uint8_t>(off::kClockHours); }
uint8_t& minutes() { return at<uint8_t>(off::kClockMinutes); }

// The step of the game's clock (CClock::Update, inlined in the game's loop) is jumped over, as SA-MP makes that function
// return at once: hours, minutes and seconds stay.
bool let_clock_go(bool go) {
    static bool goes = true;
    if (go == goes) return true;
    constexpr uint8_t kGo[] = {0x41, 0x3B, 0xC0, 0x7F, 0x09}, kOver[] = {0xE9, 0xF6, 0x00, 0x00, 0x00};
    uint8_t* step = &at<uint8_t>(off::kClockStep);
    const bool done = go ? hooks::patch("CClock::Update", step, "E9 F6 00 00 00", kGo, sizeof(kGo))
                         : hooks::patch("CClock::Update", step, off::kSigClockStep, kOver, sizeof(kOver));
    if (done) goes = go;
    // The minutes it stood still are not made up for.
    if (done && go) at<uint32_t>(off::kClockLastTick) = at<uint32_t>(off::kTimeMs);
    return done;
}

// The clock on the screen: SA-MP empties the format it is written with, so does this.
bool g_shown = true;

void show_clock(bool on) {
    if (on == g_shown) return;
    constexpr uint8_t kPercent[] = {0x25, 0x00}, kEnd[] = {0x00, 0x00};
    uint8_t* format = &at<uint8_t>(off::kHudClockFormat);
    const bool done = on ? hooks::patch("the clock on the screen", format, "00 00 2E 00 32 00 64 00 3A 00", kPercent, 2)
                         : hooks::patch("the clock on the screen", format, off::kSigHudClockFormat, kEnd, 2);
    if (done) g_shown = on;
}

using PlayerInfo = void(__fastcall*)(uintptr_t hud, int32_t money, int32_t hour, int32_t minute, const float* colour);
PlayerInfo o_player_info = nullptr;

void __fastcall hk_player_info(uintptr_t hud, int32_t money, int32_t hour, int32_t minute, const float* colour) {
    // It is written only when it is another time than before: hour 99 is written once, as nothing.
    o_player_info(hud, money, g_shown ? hour : 99, g_shown ? minute : 0, colour);
}

// Weathers past the game's last one, see oddsky.h. The game itself hears of one without effects.
bool g_odd_ready = false;
int g_later = 0;  // while colours are looked up: how many times of day further on

int for_the_game(int weather) { return !odd(weather) ? weather : g_odd_ready ? kNoEffects : look_of(weather).weather; }

using ColoursForFn = void(__fastcall*)(const void* place, void* colours);
using ColourSetFn = uintptr_t(__fastcall*)(uintptr_t set, int32_t time, int32_t weather);
using SkyUpdateFn = void(__fastcall*)(uintptr_t sky);
using TimeOfDayFn = float(__fastcall*)(uintptr_t game);
ColoursForFn o_colours_for = nullptr;
ColourSetFn o_colour_set = nullptr;
SkyUpdateFn o_sky_update = nullptr;
TimeOfDayFn o_time_of_day = nullptr;

void __fastcall hk_colours_for(const void* place, void* colours) {
    int16_t &before = at<int16_t>(off::kWeatherOld), &next = at<int16_t>(off::kWeatherNew);
    const int16_t was_before = before, was_next = next;
    if (g_begun && odd(g_weather)) {
        if (before == kNoEffects) before = static_cast<int16_t>(g_weather);
        if (next == kNoEffects) next = static_cast<int16_t>(g_weather);
    }
    o_colours_for(place, colours);
    before = was_before;
    next = was_next;
}

uintptr_t __fastcall hk_colour_set(uintptr_t set, int32_t time, int32_t weather) {
    if (!odd(weather)) return o_colour_set(set, time, weather);
    const Look look = look_of(weather);
    g_later = look.later;
    const uintptr_t made = o_colour_set(set, time_later(time, look.later), look.weather);
    g_later = 0;
    return made;
}

void __fastcall hk_sky_update(uintptr_t sky) {
    int32_t &before = mem::field<int32_t>(sky, off::kSkyWeatherOld), &next = mem::field<int32_t>(sky, off::kSkyWeatherNew);
    if (g_begun && odd(g_weather)) {
        const Look look = look_of(g_weather);
        if (before == kNoEffects) before = look.weather;
        if (next == kNoEffects) next = look.weather, g_later = look.later;
    }
    o_sky_update(sky);
    g_later = 0;
}

float __fastcall hk_time_of_day(uintptr_t game) {
    const float hour = o_time_of_day(game);
    return g_later ? hour_later(hour, g_later) : hour;
}

bool install_odd() {
    const auto put = [](const char* name, uintptr_t rva, const char* expect, auto detour, auto& original) {
        return hooks::attach(name, &at<uint8_t>(rva), expect, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(&original));
    };
    // The time first: without it the others would only be wrong, the other way round the game would crash.
    return put("UGameterface::GetTimeOfDay", off::kFnTimeOfDay, off::kSigTimeOfDay, &hk_time_of_day, o_time_of_day) &&
           put("the sky by weather", off::kFnSkyUpdate, off::kSigSkyUpdate, &hk_sky_update, o_sky_update) &&
           put("CColourSet", off::kFnColourSet, off::kSigColourSet, &hk_colour_set, o_colour_set) &&
           put("CTimeCycle::CalcColoursForPoint", off::kFnColoursFor, off::kSigColoursFor, &hk_colours_for, o_colours_for);
}

// Each kind has lines of its own: a server whose clock runs sends the time every minute.
int g_told_time = 0, g_told_weather = 0, g_told_clock = 0;

void tell(const char* what, int& told) {
    if (told < 40 && ++told)
        SLOG("sky: %s: %02d:%02d, weather %d, the clock %s", what, g_hour, g_minute, g_weather, g_runs ? "runs" : "stands");
}

// From 500 frames a second on a frame counts as one millisecond, and two thirds of that are none: a burst of lightning
// never ended, and the street flickered for as long as the storm lasted. Frames so short end it here, as often as those
// of 60 a second do for their length, and with what the game does then.
void end_burst() {
    const float ms = at<float>(off::kTimeStep) * 20;  // a step is a fiftieth of a second
    if (!at<uint8_t>(off::kLightningBurst) || ms >= 2) return;
    constexpr float kEnds = 10.0f / 256 / 16.7f;  // in a millisecond
    static std::minstd_rand chance(GetTickCount());
    if (std::uniform_real_distribution<float>()(chance) >= ms * kEnds) return;
    const uint32_t length = std::min(at<uint32_t>(off::kFrameCounter) - at<uint32_t>(off::kLightningFrame), 20u);
    at<uint32_t>(off::kLightningLength) = length;
    at<uint32_t>(off::kThunderAt) = at<uint32_t>(off::kTimeMs) - length * 150 + 3000;
    at<uint8_t>(off::kLightningBurst) = at<uint8_t>(off::kLightningFlash) = 0;
}

}  // namespace

bool install() {
    g_odd_ready = install_odd();
    const off::CodePatch& flash = off::kFlashIsBright;
    hooks::patch("a flash of lightning is bright", &at<uint8_t>(flash.rva), flash.signature, flash.bytes, flash.size);
    if (!g_odd_ready) SLOG("sky: weathers past 22 look like those before");
    return hooks::attach("UI_HUD::UpdatePlayerInfo", &at<uint8_t>(off::kFnHudPlayerInfo), off::kSigHudPlayerInfo,
                         reinterpret_cast<void*>(&hk_player_info), reinterpret_cast<void**>(&o_player_info));
}

void begin() {
    g_begun = true;
    g_runs = false;
    g_hour = 12;
    g_minute = 0;
    g_weather = 1;
    let_clock_go(false);
    if (o_player_info) show_clock(false);
}

void set_time(int hour, int minute) {
    const bool same = hour == g_hour && minute == g_minute;
    g_hour = hour;
    g_minute = minute;
    g_new_time = true;
    if (!same) tell("the server sets the time", g_told_time);
}

void set_hour(int hour) {
    if (g_runs || hour == g_hour) return;
    g_hour = hour;
    tell("the server sets the hour", g_told_time);
}

void set_weather(int id) {
    const bool same = id == g_weather;
    g_weather = id;
    g_new_weather = true;
    if (!same) tell("the server sets the weather", g_told_weather);
}

void let_run(bool runs) {
    if (runs == g_runs) return;
    if (!runs) {  // it stops where it is
        g_hour = hours();
        g_minute = minutes();
    }
    g_runs = runs;
    let_clock_go(runs);
    if (o_player_info) show_clock(runs);
    tell("the server switches the clock", g_told_clock);
}

void update() {
    if (!g_begun) return;
    end_burst();
    if (!g_runs || g_new_time) {
        hours() = static_cast<uint8_t>(g_hour);
        minutes() = static_cast<uint8_t>(g_minute);
    }
    const int16_t weather = static_cast<int16_t>(for_the_game(g_weather));
    if (!g_runs || g_new_weather) at<int16_t>(off::kWeatherForced) = weather;
    if (!g_runs) at<int16_t>(off::kWeatherOld) = at<int16_t>(off::kWeatherNew) = weather;
    g_new_time = g_new_weather = false;
}

}  // namespace sampde::sky
