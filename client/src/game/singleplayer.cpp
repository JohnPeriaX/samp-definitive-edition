#include "game/singleplayer.h"

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::singleplayer {
namespace {

void __fastcall nothing(uintptr_t) {}

void (*g_manage_population)() = nullptr;
void* o_population = nullptr;

void __fastcall hk_population(uintptr_t) {
    if (g_manage_population) g_manage_population();
}

// The far gunfire of Los Santos belongs to the gangs of the story. The fog horns and the waterfall stay.
using AmbientNoiseFn = void(__fastcall*)(uintptr_t entity);
AmbientNoiseFn o_ambient_noise = nullptr;

void __fastcall hk_ambient_noise(uintptr_t entity) {
    int32_t& noise = mem::at<int32_t>(off::kAmbientNoise);
    if (noise == 1) noise = 0;
    if (noise == 0 && mem::at<int16_t>(off::kWeatherRegion) == 1) return;  // here it would pick the next shots
    o_ambient_noise(entity);
}

int g_stars = 0;

using UpdateHudFn = void(__fastcall*)(uintptr_t widget);
UpdateHudFn o_update_hud = nullptr;

// The game's own level stays 0: it brings police and helicopters, and the story gives stars for entering a city that
// is not unlocked yet. Only the HUD sees the number of the server.
void __fastcall hk_update_hud(uintptr_t widget) {
    const uintptr_t data = mem::at<uintptr_t>(off::kPlayers + off::kPlayerInfoData);
    if (!data) {
        o_update_hud(widget);
        return;
    }
    int32_t& level = mem::field<int32_t>(data, off::kWantedLevel);
    const int32_t real = level;
    level = g_stars;
    o_update_hud(widget);
    level = real;
}

// The widgets that name keys, "Zoom" for one: SA-MP has none of them. The radar, the money and the big texts are widgets
// of other kinds.
using ShowWidgetFn = void(__fastcall*)(uintptr_t widget);
ShowWidgetFn o_show_widget = nullptr;

void __fastcall hk_show_widget(uintptr_t widget) {
    if (!(mem::field<uint32_t>(widget, off::kWidgetFlags) & off::kWidgetNamesKey)) o_show_widget(widget);
}

// The game's hints in the top left corner, how to stop getting into a car for one. samp.dll 0.3.7-R1 empties
// CHud::SetHelpMessage (0x588BE0): online there are none. Here a dozen places write into the widget's queue themselves,
// so it is the queue that is kept empty.
using HintsFn = void(__fastcall*)(uintptr_t widget);
HintsFn o_hints = nullptr;

void __fastcall hk_hints(uintptr_t widget) {
    for (int i = 0; i < off::kHintSlots; ++i)
        mem::field<int32_t>(widget, off::kHints + i * off::kHintSize + off::kHintLength) = 0;
    mem::field<int32_t>(widget, off::kHintStage) = 0;
    o_hints(widget);
}

}  // namespace

void show_stars(int level) { g_stars = level; }

void remove() {
    hooks::attach("HUD update", &mem::at<uint8_t>(off::kFnUpdateHud), off::kSigUpdateHud,
                  reinterpret_cast<void*>(&hk_update_hud), reinterpret_cast<void**>(&o_update_hud));
    if (hooks::check("CPopulation::ManagePopulation", &mem::at<uint8_t>(off::kFnManagePopulation), off::kSigManagePopulation))
        g_manage_population = reinterpret_cast<void (*)()>(&mem::at<uint8_t>(off::kFnManagePopulation));
    hooks::attach("CPopulation::Update", &mem::at<uint8_t>(off::kFnPopulation), off::kSigPopulation,
                  reinterpret_cast<void*>(&hk_population), &o_population);
    for (const off::Unwanted& u : off::kUnwanted) {
        void* original = nullptr;
        hooks::attach(u.name, &mem::at<uint8_t>(u.rva), u.signature, reinterpret_cast<void*>(&nothing), &original);
    }
    // Online the time runs for everybody: choosing a weapon or a radio station does not slow the game down.
    hooks::patch("wheels: no slow motion", &mem::at<uint8_t>(off::kWheelSlowMotion), off::kSigWheelSlowMotion,
                 off::kNop8, sizeof(off::kNop8));
    hooks::attach("CWidget: onto the screen", &mem::at<uint8_t>(off::kFnShowWidget), off::kSigShowWidget,
                  reinterpret_cast<void*>(&hk_show_widget), reinterpret_cast<void**>(&o_show_widget));
    hooks::attach("the hints in the corner", &mem::at<uint8_t>(off::kFnHints), off::kSigHints,
                  reinterpret_cast<void*>(&hk_hints), reinterpret_cast<void**>(&o_hints));
    hooks::attach("CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire", &mem::at<uint8_t>(off::kFnAmbientNoise),
                  off::kSigAmbientNoise, reinterpret_cast<void*>(&hk_ambient_noise),
                  reinterpret_cast<void**>(&o_ambient_noise));
}

}  // namespace sampde::singleplayer
