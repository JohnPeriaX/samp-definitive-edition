#pragma once

#include <cstdint>

#include "game/memory.h"
#include "game/offsets.h"
#include "game/ped.h"

// The marks of the radar and the map, in the game's own table.
namespace sampde::blip {

inline uint8_t* at(int index) { return &mem::at<uint8_t>(off::kBlips) + static_cast<uintptr_t>(index) * off::kBlipSize; }

inline bool in_use(const uint8_t* blip) { return (blip[off::kBlipFlags] & off::kBlipInUse) != 0; }

inline ped::Vec3& place(uint8_t* blip) { return *reinterpret_cast<ped::Vec3*>(blip + off::kBlipPlace); }

// The one a script's handle stands for, null when it is gone.
inline uint8_t* of(int32_t handle) {
    const int index = handle & 0xFFFF;
    if (handle < 0 || index >= off::kBlipCount) return nullptr;
    uint8_t* blip = at(index);
    const bool same = *reinterpret_cast<const uint16_t*>(blip + off::kBlipCounter) == static_cast<uint16_t>(handle >> 16);
    return in_use(blip) && same ? blip : nullptr;
}

// The one the player put on the map of the menu, null: none.
inline uint8_t* own_mark() {
    for (int i = 0; i < off::kBlipCount; ++i)
        if (in_use(at(i)) && (at(i)[off::kBlipKind] & off::kBlipOwnMark)) return at(i);
    return nullptr;
}

}  // namespace sampde::blip
