#include "game/native.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>

#include "debuglog.h"
#include "game/memory.h"
#include "game/offsets.h"

namespace sampde::native {
namespace {

using HandlerFn = bool(__fastcall*)(void* script, uint16_t opcode);

// SCM parameter types.
constexpr uint8_t kTypeInt32 = 1;
constexpr uint8_t kTypeLocalVar = 3;
constexpr uint8_t kTypeFloat = 6;
constexpr uint8_t kTypeText = 0x0e;  // a length byte, then the characters

// One script object for every command: the game files requested models under its address.
alignas(16) uint8_t g_script[0x200];

// CBaseModelInfo::GetModelType()
constexpr int kModelVehicle = 6;
constexpr int kModelPed = 7;

int model_type(int model) {
    if (model < 0 || model >= 20000) return -1;
    const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8);
    if (!info) return -1;
    const uintptr_t vtable = mem::field<uintptr_t>(info, 0);
    return mem::field<uint8_t(__fastcall*)(uintptr_t)>(vtable, off::kVtModelInfoType)(info);
}

}  // namespace

// The parameters of a command as text, for the debug log.
static std::string describe_params(const uint8_t* code, size_t size) {
    std::string out;
    char item[300];
    size_t at = 2;
    while (at < size) {
        const uint8_t type = code[at++];
        if ((type == kTypeInt32 || type == kTypeFloat) && at + 4 <= size) {
            int32_t i;
            float f;
            memcpy(&i, code + at, 4);
            memcpy(&f, code + at, 4);
            if (type == kTypeInt32) snprintf(item, sizeof(item), " %d", i);
            else snprintf(item, sizeof(item), " %.3f", f);
            at += 4;
        } else if (type == kTypeText && at < size) {
            const size_t n = std::min<size_t>(code[at], size - at - 1);
            snprintf(item, sizeof(item), " '%.*s'", static_cast<int>(n), reinterpret_cast<const char*>(code + at + 1));
            at += 1 + n;
        } else if (type == kTypeLocalVar && at + 2 <= size) {
            snprintf(item, sizeof(item), " ->");
            at += 2;
        } else {
            break;
        }
        out += item;
    }
    return out;
}

Command::Command(uint16_t opcode) { put(&opcode, sizeof(opcode)); }

void Command::put(const void* data, size_t size) {
    if (size_ + size > sizeof(code_)) return;
    memcpy(code_ + size_, data, size);
    size_ += size;
}

Command& Command::i(int32_t value) {
    put(&kTypeInt32, 1);
    put(&value, sizeof(value));
    return *this;
}

Command& Command::f(float value) {
    put(&kTypeFloat, 1);
    put(&value, sizeof(value));
    return *this;
}

Command& Command::s(const char* text, size_t limit) {
    const size_t n = text ? std::min(strlen(text), std::min<size_t>(limit, 255)) : 0;
    const uint8_t length = static_cast<uint8_t>(n);
    put(&kTypeText, 1);
    put(&length, 1);
    put(text, n);
    return *this;
}

Command& Command::out() {
    put(&kTypeLocalVar, 1);
    put(&outs_, sizeof(outs_));
    ++outs_;
    return *this;
}

namespace {
uint16_t g_running = 0;
}

uint16_t running() { return g_running; }

uint16_t take_running() {
    const uint16_t was = g_running;
    g_running = 0;
    return was;
}

bool Command::run() {
    uint16_t raw = 0;
    memcpy(&raw, code_, sizeof(raw));
    const uint16_t opcode = raw & 0x7fff;

    memset(g_script, 0, sizeof(g_script));
    memcpy(g_script + off::kScriptName, "noname", 7);
    const uintptr_t script = reinterpret_cast<uintptr_t>(g_script);
    mem::field<uint8_t*>(script, off::kScriptBaseIp) = code_;
    mem::field<uint8_t*>(script, off::kScriptIp) = code_ + sizeof(raw);
    mem::field<int8_t>(script, off::kScriptBrain) = -1;
    mem::field<uint8_t>(script, off::kScriptNotFlag) = static_cast<uint8_t>(raw >> 15);
    mem::field<uint8_t>(script, off::kScriptWastedCheck) = 1;

    const HandlerFn handler = opcode < off::kOpcodeHighFirst
                                  ? mem::at<HandlerFn>(off::kOpcodeTable + (opcode / 100) * sizeof(HandlerFn))
                                  : mem::fn<HandlerFn>(off::kFnOpcodesHigh);
    // The script that runs after us may still need its parameters.
    int32_t saved[16];
    int32_t* params = &mem::at<int32_t>(off::kScriptParams);
    memcpy(saved, params, sizeof(saved));
    g_running = opcode;
    handler(g_script, opcode);
    g_running = 0;
    memcpy(params, saved, sizeof(saved));

    memcpy(locals_, g_script + off::kScriptLocals, sizeof(locals_));
    const bool answer = mem::field<uint8_t>(script, off::kScriptCondResult) != 0;
    // 0214 (has_pickup_been_collected) asks of every pickup every frame: millions of lines, nothing in them.
    if (debuglog::enabled() && opcode != 0x0214) {
        std::string outs;
        for (int n = 0; n < outs_ && n < 8; ++n) outs += " " + std::to_string(locals_[n]);
        DLOG("call %04X%s%s%s", opcode, describe_params(code_, size_).c_str(), outs.empty() ? "" : " =", outs.c_str());
    }
    return answer;
}

int32_t Command::out_int(int n) const { return n >= 0 && n < 8 ? locals_[n] : 0; }

float Command::out_float(int n) const {
    const int32_t bits = out_int(n);
    float v;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

bool is_ped_model(int model) { return model_type(model) == kModelPed; }

bool is_vehicle_model(int model) { return model_type(model) == kModelVehicle; }

int vehicle_kind(int model) {
    if (!is_vehicle_model(model)) return -1;
    const uintptr_t info = mem::at<uintptr_t>(off::kModelInfos + static_cast<uintptr_t>(model) * 8);
    return mem::field<int32_t>(info, off::kModelVehicleType);
}

void request_model(int model) { Command(0x0247).i(model).run(); }

bool model_loaded(int model) { return Command(0x0248).i(model).run(); }

void release_model(int model) { Command(0x0249).i(model).run(); }

int weapon_model(int weapon) {
    // CWeaponInfo of the game: the model of every weapon type a player can hold.
    static const int kModels[] = {
        -1,  331, 333, 334, 335, 336, 337, 338, 339, 341,  // 0 fist .. 9 chainsaw
        321, 322, 323, 324, 325, 326, 342, 343, 344, -1,   // 10 dildo .. 18 molotov
        -1,  -1,  346, 347, 348, 349, 350, 351, 352, 353,  // 22 colt .. 29 mp5
        355, 356, 372, 357, 358, 359, 360, 361, 362, 363,  // 30 ak47 .. 39 satchel
        364, 365, 366, 367, 368, 369, 371,                 // 40 detonator .. 46 parachute
    };
    return weapon >= 0 && weapon < static_cast<int>(std::size(kModels)) ? kModels[weapon] : -1;
}

void request_animations(const char* file) { Command(0x04ED).s(file).run(); }

bool animations_loaded(const char* file) { return Command(0x04EE).s(file).run(); }

bool animations_exist(const char* file) {
    if (_stricmp(file, "PED") == 0) return true;
    using Find = uintptr_t(__fastcall*)(const char*);
    return mem::fn<Find>(off::kFnGetAnimationBlock)(file) != 0;
}

void release_animations(const char* file) { Command(0x04EF).s(file).run(); }

}  // namespace sampde::native
