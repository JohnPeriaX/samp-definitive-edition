#include "game/farsounds.h"

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::farsounds {

bool install() {
    bool all = true;
    for (const off::CodePatch& p : off::kFallOffAsked)
        all &= hooks::patch("a sound far away", &mem::at<uint8_t>(p.rva), p.signature, p.bytes, p.size);
    return all;
}

}  // namespace sampde::farsounds
