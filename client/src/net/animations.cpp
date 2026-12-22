#include "net/animations.h"

#include <cstring>
#include <iterator>
#include <unordered_map>

#include "net/animation_names.h"

namespace sampde::net::animations {
namespace {

static_assert(std::size(kNames) == kLast);

char upper(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

std::string upper(const char* text) {
    std::string out = text ? text : "";
    for (char& c : out) c = upper(c);
    return out;
}

// CRC-32 without the last turn, of the upper case letters.
uint32_t crc(const char* text) {
    uint32_t value = 0xFFFFFFFFu;
    for (; *text; ++text) {
        value ^= static_cast<uint8_t>(upper(*text));
        for (int bit = 0; bit < 8; ++bit) value = (value >> 1) ^ (value & 1 ? 0xEDB88320u : 0u);
    }
    return value;
}

struct Lists {
    std::unordered_map<std::string, int> whole;  // "FILE:NAME"
    std::unordered_map<uint32_t, int> keys;      // of the names, the first of each
    Lists() {
        for (int id = 1; id <= kLast; ++id) {
            const char* text = kNames[id - 1];
            whole.emplace(upper(text), id);
            if (const char* colon = std::strchr(text, ':')) keys.emplace(crc(colon + 1), id);
        }
    }
};

const Lists& lists() {
    static const Lists all;
    return all;
}

}  // namespace

const char* name(int id) { return id >= 1 && id <= kLast ? kNames[id - 1] : nullptr; }

int find(const char* file, const char* name) {
    if (!file || !name) return 0;
    const auto it = lists().whole.find(upper(file) + ":" + upper(name));
    return it == lists().whole.end() ? 0 : it->second;
}

uint32_t key(const char* name) { return crc(name); }

int find(uint32_t key) {
    const auto it = lists().keys.find(key);
    return it == lists().keys.end() ? 0 : it->second;
}

uint16_t pack(const How& how) {
    const int time = how.time > 0 ? 2 : how.time < 0 ? 1 : 0;
    return static_cast<uint16_t>((static_cast<int>(how.delta) & 0xFF) | how.loop << 8 | how.lock_x << 9 |
                                 how.lock_y << 10 | how.freeze << 11 | time << 12);
}

uint16_t pack_own(float blend) { return static_cast<uint16_t>(kByTheGame | (static_cast<int>(blend) & 0xFF)); }

How unpack(uint16_t flags) {
    How how;
    how.delta = static_cast<float>(flags & 0xFF);
    how.loop = (flags >> 8 & 1) != 0;
    how.lock_x = (flags >> 9 & 1) != 0;
    how.lock_y = (flags >> 10 & 1) != 0;
    how.freeze = (flags >> 11 & 1) != 0;
    const int time = flags >> 12 & 3;
    how.time = time == 2 ? 1 : time == 1 ? -1 : 0;
    return how;
}

}  // namespace sampde::net::animations
