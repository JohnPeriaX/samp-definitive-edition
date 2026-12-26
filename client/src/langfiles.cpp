#include "langfiles.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>

#include "lang.h"
#include "log.h"
#include "version.h"

namespace sampde::langfiles {
namespace {

constexpr wchar_t kResources[] = L"SAMPDE_LANG";  // their type; the name is the language's, see CMakeLists.txt
constexpr char kEnglish[] = "en";
constexpr char kStamp[] = "; samp-de ";
constexpr DWORD kMostBytes = 1 << 20;

std::wstring g_dir, g_ini;
std::wstring g_state;            // what the client notes down for the next start, beside the times of the loading
std::string g_chosen;            // "" = as the game
std::string g_game;              // the game's language, at first that of the last time
std::wstring g_path;             // the file in use
uint64_t g_written_at = 0;       // when it was changed, 0 = it is not there

bool same(const std::string& a, const std::string& b) { return _stricmp(a.c_str(), b.c_str()) == 0; }

// "pt-BR" -> "pt" -> ""
std::string shorter(const std::string& tag) {
    const size_t dash = tag.find_last_of("-_");
    return dash == std::string::npos ? std::string() : tag.substr(0, dash);
}

std::wstring path_of(const std::string& tag) { return g_dir + L"\\" + lang::wide(tag) + L".txt"; }

uint64_t written_at(const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA data = {};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) return 0;
    return static_cast<uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32 | data.ftLastWriteTime.dwLowDateTime;
}

std::optional<std::string> read_file(const std::wstring& path) {
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return std::nullopt;
    const DWORD size = GetFileSize(f, nullptr);
    std::string out(size <= kMostBytes ? size : 0, '\0');
    DWORD got = 0;
    const bool ok = size <= kMostBytes && ReadFile(f, out.data(), size, &got, nullptr) && got == size;
    CloseHandle(f);
    if (!ok) return std::nullopt;
    return out;
}

bool write_file(const std::wstring& path, const std::string& text) {
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(f, text.data(), static_cast<DWORD>(text.size()), &written, nullptr) && written == text.size();
    CloseHandle(f);
    return ok;
}

std::string read_ini(const std::wstring& ini, const wchar_t* section, const wchar_t* key) {
    wchar_t text[64] = {};
    GetPrivateProfileStringW(section, key, L"", text, 64, ini.c_str());
    return lang::utf8(text);
}

BOOL CALLBACK add_built_in(HMODULE module, LPCWSTR type, LPWSTR name, LONG_PTR to) {
    const HRSRC found = IS_INTRESOURCE(name) ? nullptr : FindResourceW(module, name, type);
    const HGLOBAL loaded = found ? LoadResource(module, found) : nullptr;
    const void* data = loaded ? LockResource(loaded) : nullptr;
    if (!data) return TRUE;
    std::string tag = lang::utf8(name);
    // The names of resources are in capitals: PT-BR is pt-BR again, ZH-HANS zh-Hans.
    const size_t dash = std::min(tag.find('-'), tag.size());
    const size_t capitals = tag.size() - dash == 3 ? 3 : 2;  // a country, else a way of writing
    for (size_t i = 0; i < tag.size(); ++i) {
        if ((i < dash || i >= dash + capitals) && tag[i] >= 'A' && tag[i] <= 'Z') tag[i] = static_cast<char>(tag[i] + 32);
    }
    (*reinterpret_cast<std::map<std::string, std::string>*>(to))[tag].assign(static_cast<const char*>(data), SizeofResource(module, found));
    return TRUE;
}

// The languages built into this module.
const std::map<std::string, std::string>& built_in() {
    static const std::map<std::string, std::string> files = [] {
        std::map<std::string, std::string> out;
        HMODULE self = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&add_built_in), &self);
        EnumResourceNamesW(self, kResources, &add_built_in, reinterpret_cast<LONG_PTR>(&out));
        return out;
    }();
    return files;
}

// The languages there are, those of the folder first.
std::vector<std::string> tags() {
    std::vector<std::string> out;
    const auto add = [&](const std::string& tag) {
        if (std::none_of(out.begin(), out.end(), [&](const std::string& t) { return same(t, tag); })) out.push_back(tag);
    };
    WIN32_FIND_DATAW data;
    const HANDLE h = FindFirstFileW((g_dir + L"\\*.txt").c_str(), &data);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::wstring name = data.cFileName;
            if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && name.size() > 4) add(lang::utf8(name.substr(0, name.size() - 4)));
        } while (FindNextFileW(h, &data));
        FindClose(h);
    }
    for (const auto& [tag, text] : built_in()) add(tag);
    return out;
}

const std::string* built_in(const std::string& tag) {
    for (const auto& [name, text] : built_in()) {
        if (same(name, tag)) return &text;
    }
    return nullptr;
}

// "" for a file that holds no texts at all.
std::string name_of(const std::string& tag) {
    const std::optional<std::string> own = read_file(path_of(tag));
    const std::string* text = own ? &*own : built_in(tag);
    if (!text) return {};
    const lang::File lines = lang::parse(*text);
    const std::string* name = lang::find(lines, lang::name_of(lang::Id::language_name));
    return name ? *name : lines.empty() ? std::string() : tag;
}

void put_files() {
    CreateDirectoryW(g_dir.c_str(), nullptr);
    for (const auto& [tag, text] : built_in()) {
        const std::wstring path = path_of(tag);
        const std::string copy = own_copy(text);
        const std::optional<std::string> there = read_file(path);
        if (there && *there == copy) continue;
        if (there && !is_own_copy(*there)) {
            SLOG("lang: samp-de-lang\\%s.txt was changed by the player, it stays", tag.c_str());
            continue;
        }
        if (!write_file(path, copy)) SLOG("lang: samp-de-lang\\%s.txt cannot be written (%lu)", tag.c_str(), GetLastError());
    }
}

// For those who write a file: what the client cannot make use of.
void report(const std::string& tag, const lang::File& file, const lang::File& english) {
    constexpr size_t kMost = 12;
    const std::vector<std::string> faults = lang::faults(file, english), missing = lang::missing(file);
    for (size_t i = 0; i < std::min(faults.size(), kMost); ++i) SLOG("lang: %s.txt: %s", tag.c_str(), faults[i].c_str());
    if (missing.empty()) return;
    std::string names;
    for (size_t i = 0; i < std::min(missing.size(), kMost); ++i) names += (i ? ", " : "") + missing[i];
    SLOG("lang: %s.txt has no text for %zu lines: %s%s", tag.c_str(), missing.size(), names.c_str(), missing.size() > kMost ? "..." : "");
}

std::string as_the_game(const std::vector<std::string>& there) {
    const std::string tag = match(g_game, there);
    return tag.empty() ? kEnglish : tag;
}

void load() {
    const std::vector<std::string> there = tags();
    std::string tag = match(g_chosen, there);
    if (tag.empty()) tag = as_the_game(there);  // none is chosen, or its file is gone

    g_path = path_of(tag);
    g_written_at = written_at(g_path);
    std::vector<lang::File> files;
    const std::optional<std::string> own = read_file(g_path);
    if (own) files.push_back(lang::parse(*own));
    for (std::string t = tag; !t.empty(); t = shorter(t)) {
        if (const std::string* text = built_in(t)) files.push_back(lang::parse(*text));
    }
    const std::string* text = built_in(kEnglish);
    files.push_back(text ? lang::parse(*text) : lang::File());
    if (own && !is_own_copy(*own)) report(tag, files.front(), files.back());

    std::vector<const lang::File*> order;
    for (const lang::File& file : files) order.push_back(&file);
    std::string names;
    for (const std::string& t : there) names += name_of(t);
    lang::use(tag, order, names);
    SLOG("lang: %s, %s (%s)", tag.c_str(), g_chosen.empty() ? "as the game" : "chosen by the player",
         own ? is_own_copy(*own) ? "the client's own file" : "the player's file" : "built in");
}

}  // namespace

std::string own_copy(std::string_view text) {
    std::string lines;
    for (const char c : text) {
        if (c == '\r') continue;
        if (c == '\n') lines += '\r';
        lines += c;
    }
    while (!lines.empty() && (lines.back() == '\n' || lines.back() == '\r')) lines.pop_back();
    uint32_t sum = 2166136261u;  // FNV-1a, over the letters alone: some editors change how lines end
    for (const char c : lines) {
        if (c != '\r') sum = (sum ^ static_cast<uint8_t>(c)) * 16777619u;
    }
    char last[64];
    snprintf(last, sizeof(last), "%s%s, %08X\r\n", kStamp, SAMPDE_VERSION, sum);
    return "\xEF\xBB\xBF" + lines + "\r\n\r\n" + last;
}

bool is_own_copy(std::string_view file) {
    if (file.substr(0, 3) == "\xEF\xBB\xBF") file.remove_prefix(3);
    const size_t stamp = file.rfind(kStamp);
    if (stamp == std::string_view::npos) return false;
    const auto sum_of = [](std::string_view line) {
        const size_t comma = line.find(", ");
        return comma == std::string_view::npos ? std::string_view() : line.substr(comma + 2, 8);
    };
    const std::string again = own_copy(file.substr(0, stamp));
    const std::string_view sum = sum_of(file.substr(stamp));
    return sum.size() == 8 && sum == sum_of(std::string_view(again).substr(again.rfind(kStamp)));
}

std::string match(const std::string& wanted, const std::vector<std::string>& tags) {
    for (std::string tag = wanted; !tag.empty(); tag = shorter(tag)) {
        const auto it = std::find_if(tags.begin(), tags.end(), [&](const std::string& t) { return same(t, tag); });
        if (it != tags.end()) return *it;
    }
    return {};
}

void start(const std::wstring& dir) {
    g_dir = dir + L"\\samp-de-lang";
    g_ini = dir + L"\\samp-de.ini";
    g_state = dir + L"\\samp-de.loading.ini";
    g_chosen = read_ini(g_ini, L"ui", L"language");
    if (same(g_chosen, "auto")) g_chosen.clear();
    g_game = read_ini(g_state, L"game", L"language");
    if (g_game.empty()) {  // the first start: the language of Windows until the game can be asked
        wchar_t name[LOCALE_NAME_MAX_LENGTH] = {};
        if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(), SORT_DEFAULT), name, LOCALE_NAME_MAX_LENGTH, 0)) g_game = lang::utf8(name);
    }
    put_files();
    load();
}

void game_says(const std::string& tag) {
    if (tag.empty() || same(tag, g_game)) return;
    SLOG("lang: the game is in \"%s\"", tag.c_str());
    g_game = tag;
    WritePrivateProfileStringW(L"game", L"language", lang::wide(tag).c_str(), g_state.c_str());
    if (g_chosen.empty()) load();
}

void look() {
    if (!g_path.empty() && written_at(g_path) != g_written_at) load();
}

std::vector<Language> all() {
    std::vector<Language> out;
    for (const std::string& tag : tags()) {
        if (const std::string name = name_of(tag); !name.empty()) out.push_back({tag, name});
    }
    std::sort(out.begin(), out.end(), [](const Language& a, const Language& b) {
        const std::wstring x = lang::wide(a.name), y = lang::wide(b.name);
        const int order = CompareStringEx(LOCALE_NAME_INVARIANT, NORM_IGNORECASE, x.c_str(), -1, y.c_str(), -1, nullptr, nullptr, 0);
        return order == CSTR_EQUAL ? a.tag < b.tag : order == CSTR_LESS_THAN;
    });
    return out;
}

std::u16string letters_of_names() {
    std::u16string out;
    for (const Language& l : all()) {
        const std::wstring name = lang::wide(l.name);
        out.append(name.begin(), name.end());
    }
    return out;
}

std::string name_as_the_game() { return name_of(as_the_game(tags())); }

std::string chosen() { return g_chosen; }

void choose(const std::string& tag) {
    if (tag == g_chosen) return;
    g_chosen = tag;
    if (!WritePrivateProfileStringW(L"ui", L"language", tag.empty() ? L"auto" : lang::wide(tag).c_str(), g_ini.c_str()))
        SLOG("lang: samp-de.ini cannot be written (%lu)", GetLastError());
    load();
}

}  // namespace sampde::langfiles
