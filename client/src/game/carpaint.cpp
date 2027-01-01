#include "game/carpaint.h"

#include <cmath>
#include <utility>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"
#include "ui/rwmodel.h"

namespace sampde::carpaint {
namespace {

struct Entry {  // GTAColorEntry of SanAndreas/GameData/GTASA_VehColors
    ue::Name name;
    int32_t colour;
    ue::Name only_for;  // a mesh with a paint of its own; none: every vehicle
    float first[4];
    float others[4];  // on what takes the second to fourth colour; alpha 0: as the first
};
static_assert(sizeof(Entry) == 0x34);

using PaintFn = void(__fastcall*)(uintptr_t actor, int32_t which, int32_t colour, float clean);
PaintFn o_paint = nullptr;
using WhichFn = int32_t(__fastcall*)(uintptr_t actor, uintptr_t material);
WhichFn o_which = nullptr;
uintptr_t(__fastcall* g_paintjob)(uintptr_t actor) = nullptr;

Entry* find(uintptr_t actor, int colour) {
    using WorldFn = uintptr_t(__fastcall*)(uintptr_t);
    const uintptr_t world = mem::field<WorldFn>(mem::field<uintptr_t>(actor, 0), off::kVtGetWorld)(actor);
    const uintptr_t level = world ? mem::field<uintptr_t>(world, off::kWorldLevel) : 0;
    const uintptr_t settings = level ? mem::field<uintptr_t>(level, off::kLevelSettings) : 0;
    const uintptr_t table = settings ? mem::field<uintptr_t>(settings, off::kSettingsColours) : 0;
    if (!table) return nullptr;
    const auto& colours = mem::field<ue::Array<Entry>>(table, off::kColourList);
    for (int32_t i = 0; i < colours.count; ++i)
        if (colours.data[i].colour == colour) return &colours.data[i];
    return nullptr;
}

// For a colour of SA-MP's own one of the game's lends its place in the table for the length of this call.
void __fastcall hk_paint(uintptr_t actor, int32_t which, int32_t colour, float clean) {
    constexpr int kLends = 1;
    colour &= 0xFF;  // read as a signed byte where the game cleans the vehicles
    Entry* lent = colour >= kGameColours && which >= 0 && which < 4 ? find(actor, kLends) : nullptr;
    if (!lent) {
        o_paint(actor, which, colour & (kGameColours - 1), clean);
        return;
    }
    const Entry own = *lent;
    linear(colour, lent->first);
    lent->others[3] = 0;
    o_paint(actor, which, kLends, clean);
    *lent = own;
    mem::field<uint8_t>(actor, off::kActorColours + which) = static_cast<uint8_t>(colour);
}

// Which of the vehicle's colours a material takes, -1 = none. A tuning part that wears the paintjob is asked about with
// the paintjob's own material, which the game does not know here: it stayed white on a car of any colour, while the same
// material on the body was painted. The story never sees it, there a paintjob makes the whole car white.
int32_t __fastcall hk_which(uintptr_t actor, uintptr_t material) {
    const int32_t which = o_which(actor, material);
    if (which >= 0 || !material || mem::field<int32_t>(actor, off::kActorPaintjob) < 0) return which;
    return material == g_paintjob(actor) ? 0 : which;
}

}  // namespace

void linear(int colour, float out[4]) {
    const uint32_t c = rwmodel::vehicle_colour(colour);  // 0xFFBBGGRR
    for (int k = 0; k < 3; ++k) {
        const float s = static_cast<float>(c >> (8 * k) & 0xFF) / 255.0f;
        const float light = s <= 0.04045f ? s / 12.92f : std::pow((s + 0.055f) / 1.055f, 2.4f);
        out[k] = std::pow(light, 1 / 1.1f);  // the 128 of San Andreas are that much lighter in this game
    }
    out[3] = 1;
}

int paintjob(uintptr_t car, int number) {
    constexpr int kMost = 3;
    const uintptr_t actor = mem::field<uintptr_t>(car, off::kEntityRwObject);
    if (number < 0 || number > kMost || !actor || !g_paintjob) return kKeep;
    int32_t& worn = mem::field<int32_t>(actor, off::kActorPaintjob);
    const auto there = [&](int32_t one) {
        const int32_t was = std::exchange(worn, one);
        const bool is = g_paintjob(actor) != 0;
        worn = was;
        return is;
    };
    return there(number) ? number : there(0) ? kPlain : kKeep;
}

void install() {
    if (hooks::check("the paintjob of a vehicle", &mem::at<uint8_t>(off::kFnPaintjobMaterial), off::kSigPaintjobMaterial)) {
        g_paintjob = reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t)>(&mem::at<uint8_t>(off::kFnPaintjobMaterial));
        hooks::attach("the paint a material takes", &mem::at<uint8_t>(off::kFnPaintOfMaterial), off::kSigPaintOfMaterial,
                      reinterpret_cast<void*>(&hk_which), reinterpret_cast<void**>(&o_which));
    }
    if (!hooks::attach("the paint of a vehicle", &mem::at<uint8_t>(off::kFnPaintVehicle), off::kSigPaintVehicle,
                       reinterpret_cast<void*>(&hk_paint), reinterpret_cast<void**>(&o_paint)))
        return;
    for (const off::CodePatch& p : off::kColourMasks)
        hooks::patch("a vehicle's colour, all of it", &mem::at<uint8_t>(p.rva), p.signature, p.bytes, p.size);
}

}  // namespace sampde::carpaint
