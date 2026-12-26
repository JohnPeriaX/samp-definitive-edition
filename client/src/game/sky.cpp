#include "game/sky.h"

#include <cstdint>

#include "game/memory.h"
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

// Each kind has lines of its own: a server whose clock runs sends the time every minute.
int g_told_time = 0, g_told_weather = 0, g_told_clock = 0;

void tell(const char* what, int& told) {
    if (told < 40 && ++told)
        SLOG("sky: %s: %02d:%02d, weather %d, the clock %s", what, g_hour, g_minute, g_weather, g_runs ? "runs" : "stands");
}

}  // namespace

bool install() {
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
    if (!g_runs || g_new_time) {
        hours() = static_cast<uint8_t>(g_hour);
        minutes() = static_cast<uint8_t>(g_minute);
    }
    if (!g_runs || g_new_weather) at<int16_t>(off::kWeatherForced) = static_cast<int16_t>(g_weather);
    if (!g_runs) at<int16_t>(off::kWeatherOld) = at<int16_t>(off::kWeatherNew) = static_cast<int16_t>(g_weather);
    g_new_time = g_new_weather = false;
}

}  // namespace sampde::sky
