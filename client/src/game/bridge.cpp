#include "game/bridge.h"

#include <cstring>

#include "game/offsets.h"

namespace sampde::bridge {
namespace {

uint8_t* g_space = nullptr;

int32_t* slot(int index) { return reinterpret_cast<int32_t*>(g_space + static_cast<size_t>(index) * 4); }

}  // namespace

void init(uintptr_t exe_base) { g_space = reinterpret_cast<uint8_t*>(exe_base + off::kScriptSpace); }

bool ready() {
    if (!g_space) return false;
    // Our MAIN code: a jump over the remote player slots (0002 with a 32-bit label), then
    // 03A4 SCRIPT_NAME 'MAIN', and the magic the script sets once it runs.
    static const uint8_t kJump[] = {0x02, 0x00, 0x01};
    static const uint8_t kMainHead[] = {0xA4, 0x03, 0x09, 'M', 'A', 'I', 'N'};
    const uint8_t* main = g_space + off::kScmMainCode;
    if (memcmp(main, kJump, sizeof(kJump)) != 0) return false;
    uint32_t start = 0;
    memcpy(&start, main + sizeof(kJump), sizeof(start));
    if (start <= off::kScmMainCode || start > 0x20000) return false;
    return memcmp(g_space + start, kMainHead, sizeof(kMainHead)) == 0 && *slot(kMagic) == kMagicValue;
}

int32_t get(int index) { return *slot(index); }

float get_float(int index) {
    float v;
    memcpy(&v, slot(index), sizeof(v));
    return v;
}

void set(int index, int32_t value) { *slot(index) = value; }

void set_float(int index, float value) { memcpy(slot(index), &value, sizeof(value)); }

void request_spawn(float x, float y, float z, float heading, int skin) {
    set_float(kSpawnX, x);
    set_float(kSpawnY, y);
    set_float(kSpawnZ, z);
    set_float(kSpawnA, heading);
    set(kSpawnSkin, skin);
    set(kCmd, kCmdSpawn);
}

void request_view() { set(kCmd, kCmdView); }

}  // namespace sampde::bridge
