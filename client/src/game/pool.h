#pragma once

#include <cstdint>

// The game's CPool objects. A script handle is (slot << 8) | the slot's flag byte.
namespace sampde::pool {

struct Pool {
    uint8_t* objects;
    uint8_t* flags;  // per slot: bit 7 = free, the rest counts the reuses
    int32_t size;
    int32_t last_used;  // the search for a free slot goes on from here
    bool owns_arrays;
};

inline uintptr_t from_handle(const Pool* p, uintptr_t object_size, int32_t handle) {
    if (!p || handle < 0) return 0;
    const int32_t index = handle >> 8;
    if (index >= p->size || p->flags[index] != static_cast<uint8_t>(handle)) return 0;
    return reinterpret_cast<uintptr_t>(p->objects) + static_cast<uintptr_t>(index) * object_size;
}

inline int32_t handle_of(const Pool* p, uintptr_t object_size, uintptr_t object) {
    const uintptr_t first = p ? reinterpret_cast<uintptr_t>(p->objects) : 0;
    if (!p || object < first) return -1;
    const uintptr_t index = (object - first) / object_size;
    if ((object - first) % object_size != 0 || index >= static_cast<uintptr_t>(p->size)) return -1;
    const uint8_t flag = p->flags[index];
    if (flag & 0x80) return -1;
    return static_cast<int32_t>(index << 8) | flag;
}

inline int free_slots(const Pool* p) {
    int n = 0;
    for (int32_t i = 0; p && i < p->size; ++i) n += p->flags[i] >> 7;
    return n;
}

}  // namespace sampde::pool
