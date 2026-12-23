#pragma once

#include <cstdint>

// The game lets no key and no click through until the Social Club has signed the player in. With every one of them it also
// stops for a window of Windows, "Connecting to Social Club... Please wait", until somebody presses OK: whoever clicks
// while the game starts or closes gets it, and loses half a minute. The input still has to wait, only the window is gone;
// when the sign-in does not come at all, the game may say so.
namespace sampde::socialclub {

bool install();

// When the window may come: input has been waiting for a minute. The rule alone, for the tests.
struct Patience {
    uint64_t since = 0;  // ms: the first input that had to wait
    uint64_t last = 0;   // the latest one

    bool over(uint64_t now) {
        constexpr uint64_t kMost = 60000, kAnotherTime = 30000;
        if (!last || now - last > kAnotherTime) since = now;
        last = now;
        if (now - since < kMost) return false;
        since = now;
        return true;
    }
};

}  // namespace sampde::socialclub
