#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

// What a TrueType file says of its letters' size.
namespace sampde::fontfile {

// The height of a line of this font in its em, as FreeType counts it: letters of two fonts are of one size when their em
// is the same, and Dear ImGui is told the height of a line. 0: not a font.
inline float line_per_em(const std::vector<uint8_t>& file) {
    const auto u16 = [&](size_t at) -> unsigned { return at + 2 <= file.size() ? unsigned{file[at]} << 8 | file[at + 1] : 0; };
    const auto i16 = [&](size_t at) { return static_cast<int16_t>(u16(at)); };
    const auto u32 = [&](size_t at) -> size_t { return size_t{u16(at)} << 16 | u16(at + 2); };
    if (file.size() < 16) return 0;
    const size_t font = memcmp(file.data(), "ttcf", 4) ? 0 : u32(12);  // the first of a collection
    const auto table = [&](const char* name) -> size_t {
        for (unsigned i = 0, count = u16(font + 4); i < count; ++i) {
            const size_t entry = font + 12 + size_t{i} * 16;
            if (entry + 16 <= file.size() && !memcmp(file.data() + entry, name, 4)) return u32(entry + 8);
        }
        return 0;
    };
    const size_t head = table("head"), lines = table("hhea"), windows = table("OS/2");
    const unsigned em = head ? u16(head + 18) : 0;
    if (!em || !lines) return 0;
    int up = i16(lines + 4), down = i16(lines + 6);
    if (windows && (u16(windows + 62) & 0x80 || (!up && !down))) up = i16(windows + 68), down = i16(windows + 70);
    if (!up && !down && windows) up = static_cast<int>(u16(windows + 74)), down = -static_cast<int>(u16(windows + 76));
    return static_cast<float>(up - down) / static_cast<float>(em);
}

}  // namespace sampde::fontfile
