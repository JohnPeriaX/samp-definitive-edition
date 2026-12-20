#include "game/gamefiles.h"

#include <windows.h>

#include <cstring>

#include "game/memory.h"
#include "game/offsets.h"
#include "hooks.h"
#include "log.h"

namespace sampde::gamefiles {
namespace {

using OpenFn = uintptr_t(__fastcall*)(const char* path, const char* mode);
using CloseFn = int32_t(__fastcall*)(uintptr_t file);

bool available() {
    static const bool ok = hooks::check("CFileMgr::OpenFile", &mem::at<uint8_t>(off::kFnFileOpen), off::kSigFileOpen) &&
                           hooks::check("CFileMgr::CloseFile", &mem::at<uint8_t>(off::kFnFileClose),
                                        off::kSigFileClose);
    return ok;
}

uintptr_t open(const char* path) {
    __try {
        return mem::fn<OpenFn>(off::kFnFileOpen)(path, "rb");
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

// UE4's TArray<uint8>.
struct Bytes {
    uint8_t* data = nullptr;
    int32_t size = 0, room = 0;
};
using LoadFn = bool(__fastcall*)(Bytes* out, const wchar_t* path, uint32_t flags);
using FreeFn = void(__fastcall*)(void* memory);
constexpr uint32_t kSilent = 2;  // FILEREAD_Silent

bool load(Bytes& out, const wchar_t* path) {
    __try {
        return mem::fn<LoadFn>(off::kFnLoadFileToArray)(&out, path, kSilent);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

}  // namespace

std::vector<uint8_t> load_content(const std::string& path, bool quiet) {
    static const bool ok = hooks::check("FFileHelper::LoadFileToArray", &mem::at<uint8_t>(off::kFnLoadFileToArray),
                                        off::kSigLoadFileToArray) &&
                           hooks::check("FMemory::Free", &mem::at<uint8_t>(off::kFnMemoryFree), off::kSigMemoryFree);
    std::vector<uint8_t> out;
    if (!ok) return out;
    const std::wstring full = L"../../../Gameface/Content/" + std::wstring(path.begin(), path.end());
    Bytes file;
    if (load(file, full.c_str()) && file.data && file.size > 0) out.assign(file.data, file.data + file.size);
    else if (!quiet) SLOG("gamefiles: %s is not there", path.c_str());
    if (file.data) mem::fn<FreeFn>(off::kFnMemoryFree)(file.data);
    return out;
}

std::vector<uint8_t> read(const char* path) {
    std::vector<uint8_t> out;
    if (!available()) return out;
    const uintptr_t file = open(path);
    if (!file) {
        SLOG("gamefiles: %s is not there", path);
        return out;
    }
    const uint8_t* data = mem::field<const uint8_t*>(file, off::kFileData);
    const int32_t size = mem::field<int32_t>(file, off::kFileSize);
    if (data && size > 0) out.assign(data, data + size);
    mem::fn<CloseFn>(off::kFnFileClose)(file);
    return out;
}

std::vector<uint8_t> content(const std::string& path) { return load_content(path, false); }
std::vector<uint8_t> content_if_there(const std::string& path) { return load_content(path, true); }

void free_memory(void* memory) {
    static const bool ok = hooks::check("FMemory::Free", &mem::at<uint8_t>(off::kFnMemoryFree), off::kSigMemoryFree);
    if (memory && ok) mem::fn<FreeFn>(off::kFnMemoryFree)(memory);
}

bool font_metrics(uint8_t (&out)[2][0xd2]) {
    static_assert(sizeof(out[0]) == off::kFontMetricsSize);
    memcpy(out, &mem::at<uint8_t>(off::kFontMetrics), sizeof(out));
    // 'A' of both fonts is somewhere between narrow and wide once DATA\FONTS.DAT is read.
    for (const auto& font : out) {
        if (font[33] < 5 || font[33] > 40) return false;
    }
    return true;
}

}  // namespace sampde::gamefiles
