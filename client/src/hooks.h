#pragma once

#include <windows.h>

namespace sampde::hooks {

bool init();

// While one of these lives, what is attached is only prepared, and at its end all of it starts at once. Each hook alone
// stops every thread of the process and looks for them among all of Windows, 30 ms a time: with a hundred of them the
// game started three seconds later.
class Together {
public:
    Together();
    ~Together();
    Together(const Together&) = delete;
    Together& operator=(const Together&) = delete;
};

// Detours `target` if its first bytes equal `expect` (hex, e.g. "40 53 48 83 EC 40").
// On a mismatch nothing is patched: the exe is not the build the offsets came from.
bool attach(const char* name, void* target, const char* expect, void* detour, void** original);

// True if the code at `target` starts with `expect` (logged when it does not): for functions we only call.
bool check(const char* name, const void* target, const char* expect);

// Writes `bytes` over code that equals `expect` now; the same rule as for attach.
bool patch(const char* name, void* target, const char* expect, const void* bytes, size_t size);

// Detours an exported system function, for every caller in the process.
bool attach_api(const wchar_t* module, const char* func, void* detour, void** original);

// Replaces `func` from `dll` in the import table of `module`.
bool patch_iat(HMODULE module, const char* dll, const char* func, void* detour, void** original);

}  // namespace sampde::hooks
