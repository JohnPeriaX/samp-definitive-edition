#include "userfiles.h"

#include <windows.h>
#include <shlobj.h>

#include <initializer_list>

namespace sampde {
namespace {

std::wstring folder(std::initializer_list<const wchar_t*> parts) {
    PWSTR documents = nullptr;
    std::wstring path;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &documents))) path = documents;
    CoTaskMemFree(documents);
    if (path.empty()) return path;
    for (const wchar_t* part : parts) {
        if (!*part) continue;
        path.append(L"\\").append(part);
        if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return {};
    }
    return path;
}

constexpr wchar_t kOfTheGame[] = L"GTA San Andreas User Files";

}  // namespace

std::wstring user_dir(const wchar_t* inside) { return folder({kOfTheGame, L"SAMP", inside}); }
std::wstring gallery_dir() { return folder({kOfTheGame, L"Gallery"}); }

}  // namespace sampde
