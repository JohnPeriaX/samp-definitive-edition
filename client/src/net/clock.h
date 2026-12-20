#pragma once

#include <windows.h>

#include <cstdint>

namespace sampde::net {

// Microseconds on a steady clock, fine enough to tell frames and packets apart.
inline uint64_t now_us() {
    static const uint64_t freq = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return static_cast<uint64_t>(f.QuadPart);
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    const uint64_t c = static_cast<uint64_t>(t.QuadPart);
    return c / freq * 1000000 + c % freq * 1000000 / freq;
}

}  // namespace sampde::net
