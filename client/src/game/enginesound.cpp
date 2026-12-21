#include "game/enginesound.h"

#include <utility>

#include "game/memory.h"
#include "game/offsets.h"

namespace sampde::enginesound {

int end_old(uintptr_t vehicle_audio) {
    int ended = 0;
    for (int i = 0; i < off::kAudioFadingSoundCount; ++i) {
        const uintptr_t sound = std::exchange(
            mem::field<uintptr_t>(vehicle_audio, off::kAudioFadingSounds + static_cast<uintptr_t>(i) * sizeof(uintptr_t)), 0);
        if (!sound) continue;
        ++ended;
        // The sound manager gives a sound that has ended to somebody else.
        if (mem::field<uintptr_t>(sound, off::kSoundEntity) != vehicle_audio) continue;
        mem::field<uint16_t>(sound, off::kSoundFlags) &= static_cast<uint16_t>(~off::kSoundAsksEntity);
        mem::field<uint16_t>(sound, off::kSoundStop) = 1;
    }
    return ended;
}

}  // namespace sampde::enginesound
