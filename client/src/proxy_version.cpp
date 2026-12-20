#include "proxy_version.h"

#include <windows.h>

// Read by the jump stubs in proxy_stubs.asm; order must match them.
extern "C" void* g_version_procs[15] = {};

namespace {

const char* const kProcNames[15] = {
    "GetFileVersionInfoA",     "GetFileVersionInfoByHandle", "GetFileVersionInfoExA",
    "GetFileVersionInfoExW",   "GetFileVersionInfoSizeA",    "GetFileVersionInfoSizeExA",
    "GetFileVersionInfoSizeExW", "GetFileVersionInfoSizeW",  "GetFileVersionInfoW",
    "VerFindFileA",            "VerFindFileW",               "VerInstallFileA",
    "VerInstallFileW",         "VerQueryValueA",             "VerQueryValueW",
};

// Target for exports the system DLL does not have: fail like a missing feature would.
BOOL WINAPI missing_export() {
    SetLastError(ERROR_PROC_NOT_FOUND);
    return FALSE;
}

}  // namespace

namespace sampde {

bool proxy_version_init() {
    wchar_t path[MAX_PATH];
    const UINT len = GetSystemDirectoryW(path, MAX_PATH);
    HMODULE real = nullptr;
    if (len > 0 && len < MAX_PATH - 16) {
        wcscat_s(path, L"\\version.dll");
        real = LoadLibraryW(path);
    }
    for (int i = 0; i < 15; ++i) {
        FARPROC proc = real ? GetProcAddress(real, kProcNames[i]) : nullptr;
        g_version_procs[i] = proc ? reinterpret_cast<void*>(proc) : reinterpret_cast<void*>(&missing_export);
    }
    return real != nullptr;
}

}  // namespace sampde
