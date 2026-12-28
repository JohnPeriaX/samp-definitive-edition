#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace sampde::vehicleprototype {
inline bool valid_col3(const std::vector<uint8_t>& data) {
    if (data.size() <= 120 || data.size() > 65536 || std::memcmp(data.data(), "COL3", 4)) return false;
    auto u16 = [&](size_t p) { uint16_t v; std::memcpy(&v, data.data() + p, sizeof(v)); return v; };
    auto u32 = [&](size_t p) { uint32_t v; std::memcpy(&v, data.data() + p, sizeof(v)); return v; };
    if (u32(4) != data.size() - 8) return false;
    const size_t spheres = u16(0x48), boxes = u16(0x4a), faces = u16(0x4c);
    const size_t sphere_at = size_t(u32(0x54)) + 4, box_at = size_t(u32(0x58)) + 4;
    const size_t vertex_at = size_t(u32(0x60)) + 4, face_at = size_t(u32(0x64)) + 4;
    auto fits = [&](size_t at, size_t n, size_t stride) {
        return at >= 0x78 && at <= data.size() && n <= (data.size() - at) / stride;
    };
    if ((spheres && !fits(sphere_at, spheres, 20)) || (boxes && !fits(box_at, boxes, 28)) ||
        (faces && (!fits(face_at, faces, 8) || vertex_at < 0x78 || vertex_at > face_at))) return false;
    if (faces) {
        const size_t vertices = (face_at - vertex_at) / 6;
        for (size_t i = 0; i < faces; ++i)
            for (size_t j = 0; j < 3; ++j)
                if (u16(face_at + i * 8 + j * 2) >= vertices) return false;
    }
    return true;
}
}
