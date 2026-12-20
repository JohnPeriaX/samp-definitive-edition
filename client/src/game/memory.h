#pragma once

#include <cstdint>

// Raw access to the game's memory by the RVAs in offsets.h. Game thread only.
namespace sampde::mem {

inline uintptr_t g_base = 0;  // SanAndreas.exe, set once by boot::install

template <typename T>
T& at(uintptr_t rva) {
    return *reinterpret_cast<T*>(g_base + rva);
}

template <typename T>
T& field(uintptr_t object, uintptr_t offset) {
    return *reinterpret_cast<T*>(object + offset);
}

template <typename Fn>
Fn fn(uintptr_t rva) {
    return reinterpret_cast<Fn>(g_base + rva);
}

}  // namespace sampde::mem
