#include "ui/classic.h"

#include <windows.h>

#include <algorithm>
#include <cwctype>
#include <map>
#include <mutex>

#include "log.h"
#include "ui/sprites.h"

namespace sampde::classic {
namespace {

std::wstring lower(std::wstring s) {
    for (wchar_t& c : s) c = static_cast<wchar_t>(std::towlower(c));
    return s;
}

std::wstring trim(const std::wstring& s) {
    const size_t a = s.find_first_not_of(L" \t\r\n"), b = s.find_last_not_of(L" \t\r\n");
    return a == std::wstring::npos ? std::wstring() : s.substr(a, b - a + 1);
}

std::string utf8(const std::wstring& s) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(std::max(n, 0)), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), n, nullptr, nullptr);
    return out;
}

// The lines of an INI section: "key=value" or a bare name.
std::vector<std::wstring> section(const std::wstring& ini, const std::wstring& name) {
    std::vector<wchar_t> buf(1 << 16);
    const DWORD got = GetPrivateProfileSectionW(name.c_str(), buf.data(), static_cast<DWORD>(buf.size()), ini.c_str());
    std::vector<std::wstring> out;
    for (size_t at = 0; at < got && buf[at];) {
        const std::wstring line(&buf[at]);
        at += line.size() + 1;
        const std::wstring t = trim(line);
        if (!t.empty() && t[0] != L';' && t[0] != L'#') out.push_back(t);
    }
    return out;
}

struct Winner {
    int priority = 0;
    std::wstring mod, path;
};

// Lower case file name -> the mod's file Mod Loader uses for it.
struct Mods {
    std::map<std::wstring, Winner> files;
    size_t mods = 0;
};

void walk(const std::wstring& dir, int depth, const std::wstring& mod, int priority, Mods& out, size_t& budget) {
    WIN32_FIND_DATAW f;
    const HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring name = f.cFileName;
        if (name == L"." || name == L".." || budget == 0) continue;
        --budget;
        const std::wstring path = dir + L"\\" + name;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth < 8 && name[0] != L'.') walk(path, depth + 1, mod, priority, out, budget);
            continue;
        }
        Winner& w = out.files[lower(name)];
        // The higher priority wins; between equals the first mod by name, so it does not change from run to run.
        if (w.path.empty() || priority > w.priority || (priority == w.priority && lower(mod) < lower(w.mod))) {
            w = {priority, mod, path};
        }
    } while (FindNextFileW(h, &f));
    FindClose(h);
}

Mods read_mods(const std::wstring& game) {
    Mods out;
    const std::wstring folder = game + L"\\modloader", ini = folder + L"\\modloader.ini";
    if (GetFileAttributesW(folder.c_str()) == INVALID_FILE_ATTRIBUTES) return out;
    wchar_t buf[256] = {};
    GetPrivateProfileStringW(L"Folder.Config", L"Profile", L"Default", buf, 256, ini.c_str());
    const std::wstring profile = L"Profiles." + trim(buf);
    GetPrivateProfileStringW((profile + L".Config").c_str(), L"IgnoreAllMods", L"false", buf, 256, ini.c_str());
    if (lower(trim(buf)) == L"true") return out;
    std::map<std::wstring, int> priority;
    for (const std::wstring& line : section(ini, profile + L".Priority")) {
        const size_t eq = line.find(L'=');
        if (eq != std::wstring::npos) priority[lower(trim(line.substr(0, eq)))] = _wtoi(line.c_str() + eq + 1);
    }
    std::map<std::wstring, bool> ignored;
    for (const std::wstring& line : section(ini, profile + L".IgnoreMods")) ignored[lower(line)] = true;

    WIN32_FIND_DATAW f;
    const HANDLE h = FindFirstFileW((folder + L"\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return out;
    size_t budget = 200000;
    do {
        const std::wstring name = f.cFileName;
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || name[0] == L'.' || ignored.count(lower(name))) continue;
        const auto p = priority.find(lower(name));
        const int level = p != priority.end() ? p->second : 50;
        if (level <= 0) continue;  // priority 0: the mod is off
        ++out.mods;
        walk(folder + L"\\" + name, 1, name, level, out, budget);
    } while (FindNextFileW(h, &f));
    FindClose(h);
    return out;
}

const Mods& mods(const std::wstring& game) {
    static std::once_flag once;
    static Mods m;
    std::call_once(once, [&] {
        m = read_mods(game);
        if (m.mods) SLOG("classic: Mod Loader has %zu mods, %zu files", m.mods, m.files.size());
    });
    return m;
}

}  // namespace

std::vector<uint8_t> file(const std::string& relative, std::string* source, size_t most) {
    const std::wstring game = sprites::original_game();
    if (game.empty() || relative.empty()) return {};
    std::wstring rel(relative.begin(), relative.end());
    std::replace(rel.begin(), rel.end(), L'/', L'\\');
    const size_t slash = rel.find_last_of(L'\\');
    const std::wstring name = lower(slash == std::wstring::npos ? rel : rel.substr(slash + 1));
    std::wstring path = game + L"\\" + rel;
    const Mods& m = mods(game);
    const auto it = m.files.find(name);
    if (it != m.files.end()) path = it->second.path;

    std::vector<uint8_t> data;
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return data;
    LARGE_INTEGER size = {};
    if (GetFileSizeEx(f, &size) && size.QuadPart > 0 && static_cast<uint64_t>(size.QuadPart) <= most) {
        data.resize(static_cast<size_t>(size.QuadPart));
        size_t done = 0;
        while (done < data.size()) {
            DWORD got = 0;
            const DWORD want = static_cast<DWORD>(std::min<size_t>(data.size() - done, 1u << 24));
            if (!ReadFile(f, data.data() + done, want, &got, nullptr) || got == 0) break;
            done += got;
        }
        if (done != data.size()) data.clear();
    }
    CloseHandle(f);
    if (source && !data.empty()) *source = utf8(path);
    return data;
}

}  // namespace sampde::classic
