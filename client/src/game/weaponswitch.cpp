#include "game/weaponswitch.h"

#include <intrin.h>

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"

namespace sampde::weaponswitch {
namespace {

using Slots = ue::Array<int32_t>;
using OrderFn = Slots*(__fastcall*)(Slots* out);
OrderFn o_order = nullptr;

// The mouse wheel turned from weapon to weapon as they lie around this game's weapon wheel: pistol, submachine gun,
// assault rifle, shotgun. The original goes by the numbers of the slots (0x60D850), the shotgun comes after the pistol:
// so everybody's hand has learnt it. The weapon wheel, which asks for the same list, keeps its own order.
Slots* __fastcall hk_order(Slots* out) {
    const uintptr_t asks = reinterpret_cast<uintptr_t>(_ReturnAddress());
    o_order(out);
    if (asks == mem::g_base + off::kNextWeaponAsked && out->data && out->room >= off::kWeaponSlots)
        for (out->count = 0; out->count < off::kWeaponSlots; ++out->count) out->data[out->count] = out->count;
    return out;
}

}  // namespace

bool install() {
    bool all = true;
    for (const off::CodePatch& p : off::kNoPauseAfterChange)
        all &= hooks::patch("no pause after a change of weapon", &mem::at<uint8_t>(p.rva), p.signature, p.bytes, p.size);
    return hooks::attach("the order of the weapons", &mem::at<uint8_t>(off::kFnWeaponOrder), off::kSigWeaponOrder,
                         reinterpret_cast<void*>(&hk_order), reinterpret_cast<void**>(&o_order)) && all;
}

}  // namespace sampde::weaponswitch
