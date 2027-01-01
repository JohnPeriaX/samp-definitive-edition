#include "game/pakindex.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <thread>
#include <unordered_map>

#include "game/samptextures.h"
#include "log.h"
#include "pakformat.h"

namespace sampde::pakindex {
namespace {

using pakformat::kFooter;
using pakformat::kMagic;
using pakformat::Reader;

constexpr char kContent[] = "Gameface/Content/";
constexpr char kOurs[] = "SampDe/";
constexpr int kNever = 9;

std::atomic<bool> g_ready{false}, g_started{false};
std::unordered_map<std::string, std::vector<std::string>> g_names;  // written before g_ready, then only read
const std::vector<std::string> kNone;

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

struct Footer {
    uint64_t index_offset = 0, index_size = 0;
};

bool read_footer(const uint8_t* tail, Footer& out) {
    Reader r{tail + 16, tail + kFooter};
    if (r.get<uint8_t>() != 0) return false;  // its index encrypted
    if (r.get<uint32_t>() != kMagic) return false;
    if (r.get<int32_t>() < 10) return false;  // no full directory index before version 10
    out.index_offset = r.get<uint64_t>();
    out.index_size = r.get<uint64_t>();
    return r.ok;
}

struct Primary {
    std::string mount;
    uint64_t dir_offset = 0, dir_size = 0;
};

bool read_primary(const uint8_t* data, size_t size, Primary& out) {
    Reader r{data, data + size};
    out.mount = r.text();
    r.get<int32_t>();   // entries
    r.get<uint64_t>();  // path hash seed
    if (r.get<uint32_t>()) r.skip(8 + 8 + 20);
    if (!r.get<uint32_t>()) return false;
    out.dir_offset = r.get<uint64_t>();
    out.dir_size = r.get<uint64_t>();
    return r.ok && out.dir_size > 0;
}

template <typename Fn>
bool read_directories(const uint8_t* data, size_t size, const std::string& mount, Fn&& fn) {
    Reader r{data, data + size};
    const int32_t dirs = r.get<int32_t>();
    std::string base = mount;
    while (base.rfind("../", 0) == 0) base.erase(0, 3);
    for (int32_t d = 0; d < dirs && r.ok; ++d) {
        std::string dir = r.text();
        if (dir == "/") dir.clear();
        const int32_t files = r.get<int32_t>();
        for (int32_t f = 0; f < files && r.ok; ++f) {
            const std::string file = r.text();
            r.get<int32_t>();  // where its entry is
            if (r.ok) fn(base + dir + file);
        }
    }
    return r.ok;
}

// "Gameface/Content/X/T_a.uasset" -> g_names["t_a"] += "X/T_a"
void keep(const std::string& path) {
    constexpr size_t kExt = 7;  // ".uasset"
    if (path.size() <= sizeof(kContent) - 1 + kExt || path.compare(path.size() - kExt, kExt, ".uasset") != 0) return;
    if (path.compare(0, sizeof(kContent) - 1, kContent) != 0) return;
    const size_t slash = path.find_last_of('/');
    std::string name = lower(path.substr(slash + 1, path.size() - kExt - slash - 1));
    static const char* const kKept[] = {"t_", "mi_", "sm_", "bp_", "skr_", "sk_"};
    if (std::none_of(std::begin(kKept), std::end(kKept), [&name](const char* p) { return name.rfind(p, 0) == 0; })) return;
    g_names[name].push_back(path.substr(sizeof(kContent) - 1, path.size() - kExt - (sizeof(kContent) - 1)));
}

bool read_at(HANDLE f, uint64_t offset, size_t size, std::vector<uint8_t>& out) {
    out.resize(size);
    LARGE_INTEGER at;
    at.QuadPart = static_cast<LONGLONG>(offset);
    if (!SetFilePointerEx(f, at, nullptr, FILE_BEGIN)) return false;
    size_t done = 0;
    while (done < size) {
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(std::min<size_t>(size - done, 64u << 20));
        if (!ReadFile(f, out.data() + done, want, &got, nullptr) || got == 0) return false;
        done += got;
    }
    return true;
}

int rank(const std::string& path) {  // of packages of one name the one with the least is meant
    const auto in = [&path](const char* folder) { return path.rfind(folder, 0) == 0; };
    return in(kOurs) ? 0 : in("SanAndreas/Environment/") ? 1 : in("SanAndreas/") ? 2 : in("GTA3/") || in("ViceCity/") ? kNever : 3;
}

size_t read_pak(const std::wstring& path) {
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                 FILE_FLAG_RANDOM_ACCESS, nullptr);
    if (f == INVALID_HANDLE_VALUE) return 0;
    size_t kept = 0;
    LARGE_INTEGER size = {};
    std::vector<uint8_t> buf;
    Footer footer;
    Primary primary;
    if (GetFileSizeEx(f, &size) && static_cast<uint64_t>(size.QuadPart) > kFooter &&
        read_at(f, static_cast<uint64_t>(size.QuadPart) - kFooter, kFooter, buf) && read_footer(buf.data(), footer) &&
        footer.index_size < (1u << 30) &&
        read_at(f, footer.index_offset, static_cast<size_t>(std::min<uint64_t>(footer.index_size, 4096)), buf) &&
        read_primary(buf.data(), buf.size(), primary) && primary.dir_size < (1u << 30) &&
        read_at(f, primary.dir_offset, static_cast<size_t>(primary.dir_size), buf)) {
        const size_t before = g_names.size();
        size_t files = 0;
        read_directories(buf.data(), buf.size(), primary.mount, [&](const std::string& p) {
            ++files;
            keep(p);
        });
        kept = g_names.size() - before;
        SLOG("pakindex: %ls: %zu files, %zu textures, materials and meshes", path.c_str(), files, kept);
    } else {
        SLOG("pakindex: %ls: no directory index read", path.c_str());
    }
    CloseHandle(f);
    return kept;
}

void run(std::wstring folder) {
    if (folder.empty()) {
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        folder = exe;
        folder.resize(folder.find_last_of(L"\\/") + 1);
        folder += L"..\\..\\Content\\Paks\\";
    }
    for (const wchar_t* which : {L"*.pak", L"~mods\\zzz_sampde*.pak"}) {  // of the mods only our own
        const std::wstring pattern = folder + which;
        WIN32_FIND_DATAW found;
        const HANDLE h = FindFirstFileW(pattern.c_str(), &found);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
                read_pak(pattern.substr(0, pattern.find_last_of(L'\\') + 1) + found.cFileName);
        } while (FindNextFileW(h, &found));
        FindClose(h);
    }
    SLOG("pakindex: %zu names", g_names.size());
    g_ready.store(true, std::memory_order_release);
}

}  // namespace

void start(const std::wstring& folder) {
    if (g_started.exchange(true)) return;
    std::thread(run, folder).detach();
}

bool ready() { return g_ready.load(std::memory_order_acquire); }

bool wait() {
    while (g_started.load() && !ready()) Sleep(20);
    return ready();
}

const std::vector<std::string>& find(const std::string& name) {
    if (!ready()) return kNone;
    const auto it = g_names.find(name);
    return it != g_names.end() ? it->second : kNone;
}

std::string package_name(std::string name) {
    for (char& c : name)
        if (c <= ' ' || c > '~' || std::strchr("\\/:*?\"<>|',.&!~@#", c)) c = '_';
    return name;
}

bool has_mesh(const std::string& model) {
    if (!ready() || g_names.empty()) return true;
    for (const std::string& name : {package_name(model), model})
        for (const char* prefix : {"sm_", "bp_", "skr_", "sk_"})
            for (const std::string& path : find(lower(prefix + name)))
                if (rank(path) != kNever) return true;  // GTA III's or Vice City's of that name are not this one
    return false;
}

std::string mesh_path(const std::string& model) {
    for (const std::string& name : {package_name(model), model}) {
        const std::string* best = nullptr;
        for (const std::string& path : find(lower("sm_" + name)))
            if (rank(path) != kNever && (!best || rank(path) < rank(*best))) best = &path;
        if (best) return *best;
    }
    return {};
}

std::string moved(const std::string& object) {
    constexpr size_t kGame = 6;  // "/Game/"
    const size_t dot = object.find_last_of('.'), slash = object.find_last_of('/');
    if (object.compare(0, kGame, "/Game/") != 0 || dot == std::string::npos || dot < slash) return {};
    const std::string said = lower(object.substr(kGame, dot - kGame));
    const std::string* best = nullptr;
    for (const std::string& path : find(said.substr(slash + 1 - kGame))) {
        if (lower(path) == said) return {};
        if (rank(path) != kNever && (!best || rank(path) < rank(*best))) best = &path;
    }
    return best ? object_path(*best) : std::string{};
}

std::string our_material(const std::string& dictionary, const std::string& texture) {
    for (const std::string& path : find(lower("mi_" + package_name(texture + "_" + dictionary))))
        if (rank(path) == 0) return path;
    return {};
}

std::string material(const std::string& dictionary, const std::string& texture) {
    for (const std::string& name : {texture + "_" + dictionary, texture}) {
        for (const std::string& wanted : {package_name(name), name}) {  // ours, then this game's
            const std::string* best = nullptr;
            for (const std::string& path : find(lower("mi_" + wanted)))
                if (rank(path) != kNever && (!best || rank(path) < rank(*best))) best = &path;
            if (best) return *best;
        }
    }
    return {};
}

std::string material_for(const std::string& dictionary, const std::string& texture, bool samps) {
    if (texture.empty()) return {};
    std::string path = our_material(dictionary, texture);
    if (!path.empty()) return path;
    if (samps) {
        const std::string pair = dictionary + ":" + texture;
        for (const char* other : materials::kSampsOwnPictures)
            if (pair == other) return {};
    }
    return material(dictionary, texture);
}

void add_for_test(const std::vector<std::string>& files) {
    for (const std::string& f : files) keep(f);
    g_ready.store(true, std::memory_order_release);
}

std::string object_path(const std::string& path) {
    const size_t slash = path.find_last_of('/');
    return "/Game/" + path + "." + path.substr(slash == std::string::npos ? 0 : slash + 1);
}

bool parse_tail(const uint8_t* data, size_t size, uint64_t file_size, uint64_t data_offset, Listing& out) {
    out.files.clear();
    if (size < kFooter || data_offset + size != file_size) return false;
    Footer footer;
    if (!read_footer(data + size - kFooter, footer) || footer.index_offset < data_offset) return false;
    const uint64_t index = footer.index_offset - data_offset;
    if (index >= size) return false;
    Primary primary;
    if (!read_primary(data + index, static_cast<size_t>(size - index), primary)) return false;
    if (primary.dir_offset < data_offset || primary.dir_offset - data_offset + primary.dir_size > size) return false;
    return read_directories(data + (primary.dir_offset - data_offset), static_cast<size_t>(primary.dir_size), primary.mount,
                            [&](const std::string& p) { out.files.push_back(p); });
}

}  // namespace sampde::pakindex
