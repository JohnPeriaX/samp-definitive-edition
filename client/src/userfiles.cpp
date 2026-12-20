#include "userfiles.h"

#include <windows.h>
#include <shlobj.h>

namespace sampde {

std::wstring user_dir(const wchar_t* inside) {
    PWSTR documents = nullptr;
    std::wstring path;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &documents))) path = documents;
    CoTaskMemFree(documents);
    if (path.empty()) return path;
    for (const wchar_t* part : {L"GTA San Andreas User Files", L"SAMP", inside}) {
        if (!*part) continue;
        path.append(L"\\").append(part);
        if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return {};
    }
    return path;
}

}  // namespace sampde
