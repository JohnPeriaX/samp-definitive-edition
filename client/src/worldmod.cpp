#include "worldmod.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>

#include "../res/resource.h"
#include "hooks.h"
#include "log.h"
#include "net/sha1.h"
#include "pakformat.h"

namespace sampde::worldmod {
namespace {

using pakformat::kFooter;
using pakformat::Reader;

constexpr char kScript[] = "Gameface/Content/OriginalData/GTASA/data/script/mainV1.scm";
constexpr char kPopcycle[] = "Gameface/Content/OriginalData/GTASA/data/popcycle.dat";
constexpr char kStamp[] = "Gameface/Content/samp-de-world.txt";  // what the mod is made of; the game does not read it

constexpr size_t kMainCode = 0xF1A8;               // the first command of the script's MAIN
constexpr size_t kMainSize = 0xE664 + 8;           // where the script says how long MAIN is
constexpr size_t kBridge = 12000 * 4, kBridgeEnd = 12053 * 4;  // globals our MAIN uses (client/scm/build_scm.py)
constexpr size_t kEntryHeader = 8 + 8 + 8 + 4 + 20 + 1 + 4;    // before the data of a file that is not compressed
constexpr uint64_t kMostIndex = 1u << 30, kMostFile = 64u << 20;

std::string failed(const char* what, DWORD error = GetLastError()) {
    return std::string(what) + " (error " + std::to_string(error) + ")";
}

bool read_at(HANDLE f, uint64_t offset, uint64_t size, Bytes& out) {
    out.resize(static_cast<size_t>(size));
    LARGE_INTEGER at;
    at.QuadPart = static_cast<LONGLONG>(offset);
    if (!SetFilePointerEx(f, at, nullptr, FILE_BEGIN)) return false;
    for (size_t done = 0; done < out.size();) {
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(std::min<size_t>(out.size() - done, 64u << 20));
        if (!ReadFile(f, out.data() + done, want, &got, nullptr) || got == 0) return false;
        done += got;
    }
    return true;
}

struct Handle {
    HANDLE h = INVALID_HANDLE_VALUE;
    explicit Handle(const std::wstring& path)
        : h(CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                        FILE_FLAG_RANDOM_ACCESS, nullptr)) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() {
        if (*this) CloseHandle(h);
    }
    explicit operator bool() const { return h != INVALID_HANDLE_VALUE; }
};

bool read_footer(const Handle& f, Bytes& footer) {
    LARGE_INTEGER size = {};
    if (!f || !GetFileSizeEx(f.h, &size) || size.QuadPart <= static_cast<LONGLONG>(kFooter)) return false;
    if (!read_at(f.h, static_cast<uint64_t>(size.QuadPart) - kFooter, kFooter, footer)) return false;
    Reader r{footer.data() + 16 + 1, footer.data() + kFooter};
    return r.get<uint32_t>() == pakformat::kMagic && r.get<int32_t>() == 11;
}

// One of the game's paks: its index, and its files unpacked with the game's own Oodle.
class GamePak {
public:
    explicit GamePak(const Places& where) : file_(where.game), oodle_path_(where.oodle) {}
    GamePak(const GamePak&) = delete;
    GamePak& operator=(const GamePak&) = delete;
    ~GamePak() {
        if (oodle_) FreeLibrary(oodle_);
    }

    std::string open() {
        if (!file_) return failed("the game's pak does not open");
        Bytes footer, index;
        if (!read_footer(file_, footer)) return "the game's pak is not of version 11";
        if (footer[16] != 0) return "the index of the game's pak is encrypted";
        Reader r{footer.data() + 25, footer.data() + kFooter};
        const uint64_t at = r.get<uint64_t>(), size = r.get<uint64_t>();
        for (size_t i = 0; i < 5; ++i) {
            const char* name = reinterpret_cast<const char*>(footer.data() + 61 + i * 32);
            methods_[i + 1].assign(name, strnlen(name, 32));
        }
        if (size > kMostIndex || !read_at(file_.h, at, size, index)) return "the index of the game's pak is not readable";

        r = Reader{index.data(), index.data() + index.size()};
        r.text();                                        // the mount point: ../../../
        r.get<int32_t>();                                // files
        r.get<uint64_t>();                               // seed of the path hashes
        if (r.get<uint32_t>()) r.skip(8 + 8 + 20);       // the index of path hashes
        if (!r.get<uint32_t>()) return "the game's pak has no list of folders";
        const uint64_t folders_at = r.get<uint64_t>(), folders_size = r.get<uint64_t>();
        r.skip(20);
        const int32_t length = r.get<int32_t>();
        if (length <= 0 || !r.has(static_cast<size_t>(length)) || folders_size > kMostIndex)
            return "the index of the game's pak is broken";
        entries_.assign(r.p, r.p + length);
        if (!read_at(file_.h, folders_at, folders_size, folders_)) return "the folders of the game's pak are not readable";
        return {};
    }

    std::string read(const std::string& name, Bytes& out) {
        int32_t entry = -1;
        Reader r{folders_.data(), folders_.data() + folders_.size()};
        const int32_t folders = r.get<int32_t>();
        for (int32_t d = 0; d < folders && r.ok && entry < 0; ++d) {
            std::string folder = r.text();
            if (folder == "/") folder.clear();
            const bool here = name.rfind(folder, 0) == 0 && name.find('/', folder.size()) == std::string::npos;
            const int32_t files = r.get<int32_t>();
            for (int32_t f = 0; f < files && r.ok; ++f) {
                const std::string file = r.text();
                const int32_t at = r.get<int32_t>();
                if (r.ok && here && name.compare(folder.size(), std::string::npos, file) == 0) entry = at;
            }
        }
        if (entry < 0 || static_cast<size_t>(entry) >= entries_.size()) return "the game's pak has no " + name;

        r = Reader{entries_.data() + entry, entries_.data() + entries_.size()};
        const uint32_t bits = r.get<uint32_t>();
        const uint32_t block = (bits & 0x3F) == 0x3F ? r.get<uint32_t>() : (bits & 0x3F) << 11;
        const uint32_t blocks = bits >> 6 & 0xFFFF, method = bits >> 23 & 0x3F;
        if (bits >> 22 & 1) return name + " is encrypted";
        const uint64_t at = bits >> 31 & 1 ? r.get<uint32_t>() : r.get<uint64_t>();
        const uint64_t size = bits >> 30 & 1 ? r.get<uint32_t>() : r.get<uint64_t>();
        if (!r.ok || size == 0 || size > kMostFile) return "the entry of " + name + " is broken";
        if (method == 0) return read_at(file_.h, at + kEntryHeader, size, out) ? "" : name + " is not readable";

        const uint64_t packed = bits >> 29 & 1 ? r.get<uint32_t>() : r.get<uint64_t>();
        std::vector<uint32_t> sizes;
        for (uint32_t i = 0; blocks > 1 && i < blocks; ++i) sizes.push_back(r.get<uint32_t>());
        if (blocks == 1) sizes.push_back(static_cast<uint32_t>(packed));
        if (!r.ok || sizes.empty() || packed > kMostFile) return "the entry of " + name + " is broken";
        if (method >= methods_.size() || _stricmp(methods_[method].c_str(), "Oodle") != 0)
            return name + " is packed with " + (method < methods_.size() ? methods_[method] : "an unknown method");
        if (std::string why = load_oodle(); !why.empty()) return why;

        out.resize(static_cast<size_t>(size));
        uint64_t from = at + kEntryHeader + 4 + 16 * uint64_t{blocks}, done = 0;
        Bytes part;
        for (const uint32_t s : sizes) {
            const uint64_t left = size - done, n = sizes.size() > 1 ? std::min<uint64_t>(block, left) : left;
            if (s > kMostFile || n == 0 || !read_at(file_.h, from, s, part)) return name + " is not readable";
            // The arguments after the sizes: safe with broken data, no CRC, quiet, no window, no callback, its own
            // memory, both of its phases.
            if (unpack_(part.data(), s, out.data() + done, static_cast<int64_t>(n), 1, 0, 0, nullptr, 0, nullptr, nullptr,
                        nullptr, 0, 3) != static_cast<int64_t>(n))
                return name + " does not unpack: the game's files may be damaged";
            from += s;
            done += n;
        }
        return done == size ? "" : name + " unpacks to another size";
    }

private:
    using Unpack = int64_t (*)(const uint8_t*, int64_t, uint8_t*, int64_t, int, int, int, void*, int64_t, void*, void*,
                               void*, int64_t, int);

    std::string load_oodle() {
        if (unpack_) return {};
        if (!oodle_) oodle_ = LoadLibraryExW(oodle_path_.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!oodle_) return failed("the game's oo2core_8_win64.dll does not load");
        unpack_ = reinterpret_cast<Unpack>(reinterpret_cast<void*>(GetProcAddress(oodle_, "OodleLZ_Decompress")));
        return unpack_ ? "" : "the game's oo2core_8_win64.dll has no OodleLZ_Decompress";
    }

    Handle file_;
    std::wstring oodle_path_;
    HMODULE oodle_ = nullptr;
    Unpack unpack_ = nullptr;
    std::array<std::string, 6> methods_;  // by the number an entry has; 0: not compressed
    Bytes entries_, folders_;
};

template <typename T>
void put(Bytes& out, T v) {
    const auto* p = reinterpret_cast<const uint8_t*>(&v);
    out.insert(out.end(), p, p + sizeof(T));
}

void put_text(Bytes& out, const std::string& s) {
    put(out, static_cast<int32_t>(s.size() + 1));
    out.insert(out.end(), s.begin(), s.end());
    out.push_back(0);
}

void put_sha1(Bytes& out, const uint8_t* data, size_t size) {
    for (const uint32_t w : net::sha1(data, size))
        for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<uint8_t>(w >> shift));
}

std::string hex(const uint8_t* p, size_t n) {
    static constexpr char kDigits[] = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; ++i) (s += kDigits[p[i] >> 4]) += kDigits[p[i] & 15];
    return s;
}

// FNV-1a of a path as Unreal takes it: lower case, UTF-16.
uint64_t path_hash(const std::string& path) {
    uint64_t h = 0xCBF29CE484222325;
    for (const char c : path) {
        h = (h ^ static_cast<uint8_t>(std::tolower(static_cast<unsigned char>(c)))) * 0x100000001B3;
        h = h * 0x100000001B3;  // the high byte, 0
    }
    return h;
}

// What a mod of this game and this client says of itself; empty: the game's pak cannot be read.
Bytes stamp(const Places& where, const Bytes& code) {
    Bytes footer, script;
    if (!read_footer(Handle(where.game), footer)) return {};
    put_sha1(script, code.data(), code.size());
    const std::string text = "SA-MP: Definitive Edition, the world mod: made by the client from this PC's game\nformat 1\nscript " +
                             hex(script.data(), script.size()) + "\ngame " + hex(footer.data() + 41, 20) + "\n";
    return {text.begin(), text.end()};
}

bool there(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

std::string write(const std::wstring& path, const Bytes& data) {
    CreateDirectoryW(path.substr(0, path.find_last_of(L'\\')).c_str(), nullptr);  // ~mods
    const std::wstring part = path + L".new";
    const HANDLE f = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return failed("the ~mods folder of the game cannot be written to");
    DWORD wrote = 0;
    const bool ok = WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &wrote, nullptr) && wrote == data.size();
    const DWORD error = GetLastError();
    CloseHandle(f);
    if (!ok) {
        DeleteFileW(part.c_str());
        return failed("the world mod cannot be written", error);
    }
    if (MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return {};
    const std::string why = failed("the world mod cannot be put in its place");
    DeleteFileW(part.c_str());
    return why;
}

using GetCommandLineWFn = LPWSTR(WINAPI*)();
GetCommandLineWFn o_get_command_line = nullptr;
std::once_flag g_once;
Places g_where;
Bytes g_code;

void tell(const std::string& why) {
    const LANGID ui = PRIMARYLANGID(GetUserDefaultUILanguage());
    const bool russian = ui == LANG_RUSSIAN || ui == LANG_UKRAINIAN || ui == LANG_BELARUSIAN;
    std::wstring text = russian ? L"Не удалось подготовить мир SA-MP из файлов игры:\n" : L"SA-MP's world could not be made from the game's files:\n";
    text.append(why.begin(), why.end());  // ASCII
    text += russian ? L"\n\nБез него вместо сервера запустился бы сюжет, поэтому игра закроется.\n\nПроверьте файлы игры в Steam "
                      L"(Свойства > Установленные файлы > Проверить целостность файлов игры) и зайдите снова. "
                      L"Подробности в samp-de.log рядом с SanAndreas.exe."
                    : L"\n\nWithout it the story would start instead of the server, so the game closes now.\n\nCheck the game's "
                      L"files in Steam (Properties > Installed Files > Verify integrity of game files) and join again. "
                      L"Details are in samp-de.log next to SanAndreas.exe.";
    MessageBoxW(nullptr, text.c_str(), L"SA-MP: Definitive Edition", MB_OK | MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST);
}

void make_now() {
    const ULONGLONG began = GetTickCount64();
    const std::string why = make(g_where, g_code);
    if (why.empty()) {
        SLOG("world: the world mod is made from this game's files, %llu ms", GetTickCount64() - began);
    } else if (there(g_where.mod)) {
        SLOG("world: the world mod cannot be made again, the old one stays: %s", why.c_str());
    } else {
        SLOG("world: the world mod cannot be made, the game closes: %s", why.c_str());
        tell(why);
        TerminateProcess(GetCurrentProcess(), 1);
    }
}

LPWSTR WINAPI hk_get_command_line() {
    std::call_once(g_once, make_now);
    return o_get_command_line();
}

}  // namespace

Places places(const std::wstring& win64) {
    const std::wstring paks = win64 + L"\\..\\..\\Content\\Paks";
    return {paks + L"\\pakchunk0-WindowsNoEditor.pak",
            win64 + L"\\..\\..\\..\\Engine\\Binaries\\ThirdParty\\Oodle\\Win64\\oo2core_8_win64.dll",
            paks + L"\\~mods\\zzz_sampde_world_P.pak"};
}

bool patch_script(Bytes& script, const Bytes& code) {
    static constexpr uint8_t kBegins[] = {0xA4, 0x03, 0x09, 'M', 'A', 'I', 'N', 0};  // script_name 'MAIN'
    uint32_t main = 0;
    if (code.empty() || script.size() < kMainCode + code.size()) return false;
    std::memcpy(&main, script.data() + kMainSize, sizeof(main));
    if (kMainCode + code.size() >= main || std::memcmp(script.data() + kMainCode, kBegins, sizeof(kBegins)) != 0) return false;
    if (std::any_of(script.begin() + kBridge, script.begin() + kBridgeEnd, [](uint8_t b) { return b != 0; })) return false;
    std::copy(code.begin(), code.end(), script.begin() + kMainCode);
    return true;
}

// Lines of "#Peds #Cars %dealers ...": the first two numbers become 0.
int empty_streets(Bytes& popcycle) {
    Bytes out;
    out.reserve(popcycle.size());
    int changed = 0;
    const auto space = [](uint8_t c) { return c == ' ' || c == '\t'; };
    const auto digit = [](uint8_t c) { return c >= '0' && c <= '9'; };
    for (size_t i = 0; i < popcycle.size();) {
        size_t end = i;
        while (end < popcycle.size() && popcycle[end] != '\n') ++end;
        size_t stop = end;
        if (stop > i && popcycle[stop - 1] == '\r') --stop;
        const auto run = [&popcycle, stop](size_t p, auto is) {
            while (p < stop && is(popcycle[p])) ++p;
            return p;
        };
        const size_t a = run(i, space), a_end = run(a, digit), b = run(a_end, space), b_end = run(b, digit), c = run(b_end, space);
        size_t rest = i;
        if (a_end > a && b > a_end && b_end > b && c > b_end && c < stop && digit(popcycle[c])) {
            out.insert(out.end(), popcycle.begin() + static_cast<ptrdiff_t>(i), popcycle.begin() + static_cast<ptrdiff_t>(a));
            out.push_back('0');
            out.insert(out.end(), popcycle.begin() + static_cast<ptrdiff_t>(a_end), popcycle.begin() + static_cast<ptrdiff_t>(b));
            out.push_back('0');
            rest = b_end;
            ++changed;
        }
        out.insert(out.end(), popcycle.begin() + static_cast<ptrdiff_t>(rest), popcycle.begin() + static_cast<ptrdiff_t>(stop));
        if (end < popcycle.size()) out.push_back('\n');
        i = end + 1;
    }
    popcycle = std::move(out);
    return changed;
}

Bytes pack(const std::vector<File>& files) {
    Bytes out;
    std::map<std::string, std::pair<uint32_t, uint32_t>> at;  // by name: offset, size
    for (const File& f : files) {
        at[f.name] = {static_cast<uint32_t>(out.size()), static_cast<uint32_t>(f.data.size())};
        put<uint64_t>(out, 0);  // FPakEntry again before the data: offset, size, size unpacked, method, hash, flags, block
        put<uint64_t>(out, f.data.size());
        put<uint64_t>(out, f.data.size());
        put<uint32_t>(out, 0);
        put_sha1(out, f.data.data(), f.data.size());
        put<uint8_t>(out, 0);
        put<uint32_t>(out, 0);
        out.insert(out.end(), f.data.begin(), f.data.end());
    }

    Bytes entries, hashes, folders;
    std::map<std::string, std::vector<std::pair<std::string, int32_t>>> tree;  // every folder with its files
    tree["/"];
    put<uint32_t>(hashes, static_cast<uint32_t>(at.size()));
    for (const auto& [name, where] : at) {
        const int32_t entry = static_cast<int32_t>(entries.size());
        put<uint32_t>(entries, 0xE0000000);  // offset and sizes in 32 bits, not compressed
        put<uint32_t>(entries, where.first);
        put<uint32_t>(entries, where.second);
        put<uint64_t>(hashes, path_hash(name));
        put<int32_t>(hashes, entry);
        for (size_t slash = name.find('/'); slash != std::string::npos; slash = name.find('/', slash + 1)) tree[name.substr(0, slash + 1)];
        const size_t last = name.rfind('/');
        tree[last == std::string::npos ? "/" : name.substr(0, last + 1)].emplace_back(name.substr(last + 1), entry);
    }
    put<uint32_t>(hashes, 0);  // no pruned list of folders
    put<uint32_t>(folders, static_cast<uint32_t>(tree.size()));
    for (const auto& [folder, inside] : tree) {
        put_text(folders, folder);
        put<uint32_t>(folders, static_cast<uint32_t>(inside.size()));
        for (const auto& [name, entry] : inside) {
            put_text(folders, name);
            put<int32_t>(folders, entry);
        }
    }

    Bytes index;
    const uint64_t index_at = out.size();
    const auto fill = [&](uint64_t hashes_at) {
        index.clear();
        put_text(index, "../../../");
        put<uint32_t>(index, static_cast<uint32_t>(at.size()));
        put<uint64_t>(index, 0);  // seed of the path hashes
        put<uint32_t>(index, 1);
        put<uint64_t>(index, hashes_at);
        put<uint64_t>(index, hashes.size());
        put_sha1(index, hashes.data(), hashes.size());
        put<uint32_t>(index, 1);
        put<uint64_t>(index, hashes_at + hashes.size());
        put<uint64_t>(index, folders.size());
        put_sha1(index, folders.data(), folders.size());
        put<uint32_t>(index, static_cast<uint32_t>(entries.size()));
        index.insert(index.end(), entries.begin(), entries.end());
        put<uint32_t>(index, 0);  // no entries that do not fit the short form
    };
    fill(0);  // for its size
    fill(index_at + index.size());
    for (const Bytes* part : {&index, &hashes, &folders}) out.insert(out.end(), part->begin(), part->end());

    out.insert(out.end(), 16 + 1, 0);  // no encryption
    put<uint32_t>(out, pakformat::kMagic);
    put<int32_t>(out, 11);
    put<uint64_t>(out, index_at);
    put<uint64_t>(out, index.size());
    put_sha1(out, index.data(), index.size());
    out.insert(out.end(), 5 * 32, 0);  // no methods
    return out;
}

bool fresh(const Places& where, const Bytes& code) {
    const Handle mod(where.mod);
    if (!mod) return false;
    const Bytes want = stamp(where, code);
    if (want.empty()) return true;  // no pak of the game to compare with, nor to make another from
    Bytes begin;
    return read_at(mod.h, 0, kEntryHeader + want.size(), begin) &&
           std::equal(want.begin(), want.end(), begin.begin() + kEntryHeader);
}

std::string make(const Places& where, const Bytes& code) {
    GamePak pak(where);
    std::vector<File> files = {{kStamp, stamp(where, code)}, {kScript, {}}, {kPopcycle, {}}};  // the stamp first: fresh()
    std::string why = pak.open();
    if (why.empty()) why = pak.read(kScript, files[1].data);
    if (why.empty()) why = pak.read(kPopcycle, files[2].data);
    if (!why.empty()) return why;
    if (!patch_script(files[1].data, code)) return "the game's script is not the one this client knows";
    if (empty_streets(files[2].data) < 100) return "the game's popcycle.dat is not the one this client knows";
    return write(where.mod, pack(files));
}

void prepare(HMODULE exe, HMODULE self, const std::wstring& win64) {
    const HRSRC res = FindResourceW(self, MAKEINTRESOURCEW(IDR_WORLD_MAIN), MAKEINTRESOURCEW(10));  // RT_RCDATA
    const HGLOBAL handle = res ? LoadResource(self, res) : nullptr;
    const auto* data = handle ? static_cast<const uint8_t*>(LockResource(handle)) : nullptr;
    if (!data) {
        SLOG("world: the client carries no script");
        return;
    }
    g_code.assign(data, data + SizeofResource(self, res));
    g_where = places(win64);
    if (fresh(g_where, g_code)) {
        SLOG("world: the world mod fits this game");
        return;
    }
    SLOG("world: %s", there(g_where.mod) ? "the world mod is of another game build or client: it is made again" : "no world mod yet: it is made now");
    if (!hooks::patch_iat(exe, "KERNEL32.dll", "GetCommandLineW", reinterpret_cast<void*>(&hk_get_command_line),
                          reinterpret_cast<void**>(&o_get_command_line)))
        SLOG("world: GetCommandLineW import not found, the world mod is not made");
}

}  // namespace sampde::worldmod
