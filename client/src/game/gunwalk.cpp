#include "game/gunwalk.h"

#include <cstdint>
#include <cstring>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"

namespace sampde::gunwalk {

// samp.dll 0.3.7-R1 changes two numbers of the original here. The walk comes nearer to what the keys ask for by 0.07 of
// the frame's length; there the length is a 2 (the operand at 0x61E0C2), so it is 0.14 with every frame: seven frames up
// to full speed, not a third of a second. And the steps started anew whenever the player stood (0.95 at 0x858EF0 is a 2
// during CTaskSimpleUseGun::ProcessPed): they go on where they were.
bool install() {
    if (!hooks::check("the game's 2.0", &mem::at<uint8_t>(off::kTwo), off::kSigTwo)) return false;
    uint8_t load[off::kGunMoveStepSize] = {0xF3, 0x0F, 0x10, 0x15};  // movss xmm2, [rip + to]
    const int32_t to = static_cast<int32_t>(off::kTwo - (off::kGunMoveStep + sizeof(load)));
    memcpy(load + 4, &to, sizeof(to));
    const bool quick = hooks::patch("walking with a gun: at once", &mem::at<uint8_t>(off::kGunMoveStep), off::kSigGunMoveStep, load, sizeof(load));
    constexpr uint8_t kAlways = 0xEB;  // jmp in place of jae
    const bool on = hooks::patch("walking with a gun: the steps go on", &mem::at<uint8_t>(off::kGunStepsAnew), off::kSigGunStepsAnew, &kAlways, 1);
    return quick && on;
}

}  // namespace sampde::gunwalk
