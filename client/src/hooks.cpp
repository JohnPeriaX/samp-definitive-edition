#include "hooks.h"

#include <MinHook.h>

#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstring>

#include "log.h"

namespace sampde::hooks {
namespace {

int hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

// Compares memory with a hex pattern; "??" matches any byte.
bool bytes_match(const uint8_t* mem, const char* pattern) {
    size_t i = 0;
    for (const char* p = pattern; *p;) {
        if (*p == ' ') {
            ++p;
            continue;
        }
        if (p[0] == '?' && p[1] == '?') {
            p += 2;
            ++i;
            continue;
        }
        const int hi = hex_value(p[0]);
        const int lo = p[1] ? hex_value(p[1]) : -1;
        if (hi < 0 || lo < 0) return false;
        if (mem[i] != static_cast<uint8_t>(hi * 16 + lo)) return false;
        p += 2;
        ++i;
    }
    return true;
}

bool expected(const char* name, const void* target, const char* pattern) {
    const uint8_t* b = static_cast<const uint8_t*>(target);
    if (bytes_match(b, pattern)) return true;
    SLOG("hooks: %s at %p: unexpected bytes %02X %02X %02X %02X %02X %02X %02X %02X, skipped", name, target, b[0], b[1],
         b[2], b[3], b[4], b[5], b[6], b[7]);
    return false;
}

std::atomic<DWORD> g_together{0};  // the thread that prepares its hooks

MH_STATUS start(void* target) { return g_together == GetCurrentThreadId() ? MH_QueueEnableHook(target) : MH_EnableHook(target); }

}  // namespace

Together::Together() { g_together = GetCurrentThreadId(); }

Together::~Together() {
    g_together = 0;
    const ULONGLONG before = GetTickCount64();
    const MH_STATUS st = MH_ApplyQueued();
    if (st == MH_OK) SLOG("hooks: all of them started, %llu ms", static_cast<unsigned long long>(GetTickCount64() - before));
    else SLOG("hooks: starting them failed: %s", MH_StatusToString(st));
}

bool check(const char* name, const void* target, const char* expect) { return expected(name, target, expect); }

bool init() {
    const MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) {
        SLOG("hooks: MH_Initialize failed: %s", MH_StatusToString(st));
        return false;
    }
    return true;
}

bool attach(const char* name, void* target, const char* expect, void* detour, void** original) {
    if (!expected(name, target, expect)) return false;
    MH_STATUS st = MH_CreateHook(target, detour, original);
    if (st == MH_OK) st = start(target);
    if (st != MH_OK) {
        SLOG("hooks: %s at %p failed: %s", name, target, MH_StatusToString(st));
        return false;
    }
    SLOG("hooks: %s at %p ok", name, target);
    return true;
}

bool patch(const char* name, void* target, const char* expect, const void* bytes, size_t size) {
    if (!expected(name, target, expect)) return false;
    DWORD old = 0;
    if (!VirtualProtect(target, size, PAGE_EXECUTE_READWRITE, &old)) {
        SLOG("hooks: %s at %p is not writable (%lu)", name, target, GetLastError());
        return false;
    }
    memcpy(target, bytes, size);
    VirtualProtect(target, size, old, &old);
    FlushInstructionCache(GetCurrentProcess(), target, size);
    return true;
}

bool attach_api(const wchar_t* module, const char* func, void* detour, void** original) {
    void* target = nullptr;
    MH_STATUS st = MH_CreateHookApiEx(module, func, detour, original, &target);
    if (st == MH_OK) st = start(target);
    if (st != MH_OK) {
        SLOG("hooks: %s failed: %s", func, MH_StatusToString(st));
        return false;
    }
    SLOG("hooks: %s at %p ok", func, target);
    return true;
}

bool patch_iat(HMODULE module, const char* dll, const char* func, void* detour, void** original) {
    auto* base = reinterpret_cast<uint8_t*>(module);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return false;

    for (auto* desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + dir.VirtualAddress); desc->Name; ++desc) {
        if (_stricmp(reinterpret_cast<const char*>(base + desc->Name), dll) != 0) continue;
        if (!desc->OriginalFirstThunk) continue;

        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + desc->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + desc->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            auto* by_name = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (strcmp(reinterpret_cast<const char*>(by_name->Name), func) != 0) continue;

            DWORD old = 0;
            if (!VirtualProtect(&slots->u1.Function, sizeof(void*), PAGE_READWRITE, &old)) return false;
            *original = reinterpret_cast<void*>(slots->u1.Function);
            slots->u1.Function = reinterpret_cast<ULONG_PTR>(detour);
            VirtualProtect(&slots->u1.Function, sizeof(void*), old, &old);
            return true;
        }
    }
    return false;
}

}  // namespace sampde::hooks
