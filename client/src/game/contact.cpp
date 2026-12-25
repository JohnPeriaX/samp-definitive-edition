#include "game/contact.h"

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::contact {

bool install() {
    // All of them or none: one function pushes back what the other one gives.
    for (const off::CodePatch& p : off::kTouchSteps)
        if (!hooks::check("two that touch", &mem::at<uint8_t>(p.rva), p.signature)) return false;
    bool all = true;
    for (const off::CodePatch& p : off::kTouchSteps)
        all &= hooks::patch("two that touch", &mem::at<uint8_t>(p.rva), p.signature, p.bytes, p.size);
    return all;
}

}  // namespace sampde::contact
