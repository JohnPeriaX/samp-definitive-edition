#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

// What the client knows of Unreal's .pak files (UE 4.26, version 11): pakindex.cpp reads what they list, worldmod.cpp
// reads two files of one and writes a small one.
namespace sampde::pakformat {

constexpr uint32_t kMagic = 0x5A6F12E1;
constexpr size_t kFooter = 16 + 1 + 4 + 4 + 8 + 8 + 20 + 5 * 32;  // FPakInfo of version 8 and later

// Bytes read one after another; past the end everything is zero and `ok` false.
struct Reader {
    const uint8_t* p;
    const uint8_t* end;
    bool ok = true;

    bool has(size_t n) {
        if (ok && static_cast<size_t>(end - p) >= n) return true;
        ok = false;
        return false;
    }
    template <typename T>
    T get() {
        T v{};
        if (!has(sizeof(T))) return v;
        std::memcpy(&v, p, sizeof(T));
        p += sizeof(T);
        return v;
    }
    void skip(size_t n) {
        if (has(n)) p += n;
    }
    // FString: a length with its terminating zero, negative for UTF-16.
    std::string text() {
        const int32_t n = get<int32_t>();
        std::string s;
        if (n > 0 && n < (1 << 20) && has(static_cast<size_t>(n))) {
            s.assign(reinterpret_cast<const char*>(p), static_cast<size_t>(n) - 1);
            p += n;
        } else if (n < 0 && n > -(1 << 20) && has(static_cast<size_t>(-n) * 2)) {
            for (int32_t i = 0; i < -n - 1; ++i) {
                const uint16_t c = static_cast<uint16_t>(p[2 * i] | p[2 * i + 1] << 8);
                s.push_back(c < 0x80 ? static_cast<char>(c) : '?');
            }
            p += static_cast<size_t>(-n) * 2;
        } else if (n != 0) {
            ok = false;
        }
        return s;
    }
};

}  // namespace sampde::pakformat
