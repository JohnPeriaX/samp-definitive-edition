#include "gamepak.h"

#include <algorithm>
#include <cctype>
#include <cstring>

#include "pakformat.h"

namespace sampde::gamepak {
namespace {

using pakformat::kFooter;
using pakformat::Reader;

constexpr size_t kEntryHeader = 8 + 8 + 8 + 4 + 20 + 1 + 4;  // before the data of a file that is not compressed
constexpr uint64_t kMostIndex = 1u << 30, kMostFile = 256u << 20;

std::string failed(const char* what) { return std::string(what) + " (error " + std::to_string(GetLastError()) + ")"; }

uint64_t hash_of(const char* p, size_t n, uint64_t h = 0xCBF29CE484222325) {  // FNV-1a in lower case
    for (size_t i = 0; i < n; ++i) {
        h ^= static_cast<uint8_t>(std::tolower(static_cast<unsigned char>(p[i])));
        h *= 0x100000001B3;
    }
    return h;
}

bool read_from(HANDLE f, uint64_t offset, uint64_t size, Bytes& out) {
    out.resize(static_cast<size_t>(size));
    for (size_t done = 0; done < out.size();) {
        OVERLAPPED at = {};  // the place comes with each call: threads do not move it for each other
        at.Offset = static_cast<DWORD>(offset + done);
        at.OffsetHigh = static_cast<DWORD>((offset + done) >> 32);
        DWORD got = 0;
        const DWORD want = static_cast<DWORD>(std::min<size_t>(out.size() - done, 64u << 20));
        if (!ReadFile(f, out.data() + done, want, &got, &at) || got == 0) return false;
        done += got;
    }
    return true;
}

HANDLE open_file(const std::wstring& path) {
    return CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                       FILE_FLAG_RANDOM_ACCESS, nullptr);
}

bool read_footer(HANDLE f, Bytes& footer) {
    LARGE_INTEGER size = {};
    if (!GetFileSizeEx(f, &size) || size.QuadPart <= static_cast<LONGLONG>(kFooter)) return false;
    if (!read_from(f, static_cast<uint64_t>(size.QuadPart) - kFooter, kFooter, footer)) return false;
    Reader r{footer.data() + 16 + 1, footer.data() + kFooter};
    return r.get<uint32_t>() == pakformat::kMagic && r.get<int32_t>() == 11;
}

// An FString as it lies there, without a copy: most of a pak's index is names. Those in UTF-16 are left out.
bool text_at(Reader& r, const char*& p, size_t& n) {
    const int32_t size = r.get<int32_t>();
    p = reinterpret_cast<const char*>(r.p);
    n = size > 0 ? static_cast<size_t>(size) - 1 : 0;
    r.skip(size >= 0 ? static_cast<size_t>(size) : static_cast<size_t>(-static_cast<int64_t>(size)) * 2);
    return r.ok && size >= 0;
}

struct Entry {
    uint32_t block = 0, blocks = 0, method = 0;
    uint64_t at = 0, size = 0, packed = 0;
    std::vector<uint32_t> sizes;  // of its packed blocks
};

bool entry_at(const Bytes& entries, int32_t from, Entry& e, bool& encrypted) {
    if (from < 0 || static_cast<size_t>(from) >= entries.size()) return false;
    Reader r{entries.data() + from, entries.data() + entries.size()};
    const uint32_t bits = r.get<uint32_t>();
    e.block = (bits & 0x3F) == 0x3F ? r.get<uint32_t>() : (bits & 0x3F) << 11;
    e.blocks = bits >> 6 & 0xFFFF;
    e.method = bits >> 23 & 0x3F;
    encrypted = bits >> 22 & 1;
    e.at = bits >> 31 & 1 ? r.get<uint32_t>() : r.get<uint64_t>();
    e.size = bits >> 30 & 1 ? r.get<uint32_t>() : r.get<uint64_t>();
    if (e.method != 0) {
        e.packed = bits >> 29 & 1 ? r.get<uint32_t>() : r.get<uint64_t>();
        for (uint32_t i = 0; e.blocks > 1 && i < e.blocks; ++i) e.sizes.push_back(r.get<uint32_t>());
        if (e.blocks == 1) {
            e.sizes.push_back(static_cast<uint32_t>(e.packed));
            e.block = static_cast<uint32_t>(e.size);
        }
        if (e.sizes.empty() || e.block == 0 || e.packed > kMostFile) return false;
    }
    return r.ok && e.size > 0 && e.size <= kMostFile;
}

}  // namespace

Pak::~Pak() {
    if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_);
    if (oodle_) FreeLibrary(oodle_);
}

bool Pak::read_at(uint64_t offset, uint64_t size, Bytes& out) const { return read_from(file_, offset, size, out); }

bool Pak::index_hash(const std::wstring& path, uint8_t (&out)[20]) {
    const HANDLE f = open_file(path);
    if (f == INVALID_HANDLE_VALUE) return false;
    Bytes footer;
    const bool ok = read_footer(f, footer);
    CloseHandle(f);
    if (ok) std::memcpy(out, footer.data() + 41, sizeof(out));
    return ok;
}

std::string Pak::open() {
    if (file_ != INVALID_HANDLE_VALUE) return {};
    file_ = open_file(path_);
    if (file_ == INVALID_HANDLE_VALUE) return failed("the game's pak does not open");
    Bytes footer, index, folders;
    if (!read_footer(file_, footer)) return "the game's pak is not of version 11";
    if (footer[16] != 0) return "the index of the game's pak is encrypted";
    Reader r{footer.data() + 25, footer.data() + kFooter};
    const uint64_t at = r.get<uint64_t>(), size = r.get<uint64_t>();
    for (size_t i = 0; i < 5; ++i) {
        const char* name = reinterpret_cast<const char*>(footer.data() + 61 + i * 32);
        methods_[i + 1].assign(name, strnlen(name, 32));
    }
    if (size > kMostIndex || !read_at(at, size, index)) return "the index of the game's pak is not readable";

    r = Reader{index.data(), index.data() + index.size()};
    std::string mount = r.text();  // ../../../ and maybe a folder
    while (mount.rfind("../", 0) == 0) mount.erase(0, 3);
    r.get<int32_t>();                           // files
    r.get<uint64_t>();                          // seed of the path hashes
    if (r.get<uint32_t>()) r.skip(8 + 8 + 20);  // the index of path hashes
    if (!r.get<uint32_t>()) return "the game's pak has no list of folders";
    const uint64_t folders_at = r.get<uint64_t>(), folders_size = r.get<uint64_t>();
    r.skip(20);
    const int32_t length = r.get<int32_t>();
    if (length <= 0 || !r.has(static_cast<size_t>(length)) || folders_size > kMostIndex)
        return "the index of the game's pak is broken";
    entries_.assign(r.p, r.p + length);
    if (!read_at(folders_at, folders_size, folders)) return "the folders of the game's pak are not readable";

    r = Reader{folders.data(), folders.data() + folders.size()};
    const int32_t count = r.get<int32_t>();
    const uint64_t base = hash_of(mount.data(), mount.size());
    for (int32_t d = 0; d < count && r.ok; ++d) {
        const char* p = nullptr;
        size_t n = 0;
        bool plain = text_at(r, p, n);
        const uint64_t folder = n == 1 && *p == '/' ? base : hash_of(p, n, base);
        const int32_t files = r.get<int32_t>();
        for (int32_t f = 0; f < files && r.ok; ++f) {
            const bool named = text_at(r, p, n) && plain;
            const uint64_t hash = named ? hash_of(p, n, folder) : 0;
            const int32_t entry = r.get<int32_t>();
            if (r.ok && named && entry >= 0) files_.emplace_back(hash, entry);
        }
    }
    if (!r.ok) return "the folders of the game's pak are broken";
    std::sort(files_.begin(), files_.end());
    no_oodle_ = load_oodle();
    return {};
}

int32_t Pak::entry_of(const std::string& name) const {
    const uint64_t hash = hash_of(name.data(), name.size());
    const auto it = std::lower_bound(files_.begin(), files_.end(), std::pair<uint64_t, int32_t>(hash, 0));
    return it != files_.end() && it->first == hash ? it->second : -1;
}

std::string Pak::read(const std::string& name, Bytes& out) const { return read(name, 0, kMostFile, out); }

std::string Pak::read(const std::string& name, uint64_t from, uint64_t size, Bytes& out) const {
    out.clear();
    const int32_t entry = entry_of(name);
    if (entry < 0) return "the game's pak has no " + name;
    Entry e;
    bool encrypted = false;
    const bool whole = entry_at(entries_, entry, e, encrypted);
    if (encrypted) return name + " is encrypted";
    if (!whole) return "the entry of " + name + " is broken";
    if (from >= e.size) return {};
    size = std::min(size, e.size - from);
    if (e.method == 0) return read_at(e.at + kEntryHeader + from, size, out) ? "" : name + " is not readable";
    if (e.method >= methods_.size() || _stricmp(methods_[e.method].c_str(), "Oodle") != 0)
        return name + " is packed with " + (e.method < methods_.size() ? methods_[e.method] : "an unknown method");
    if (!unpack_) return no_oodle_;

    out.resize(static_cast<size_t>(size));
    uint64_t at = e.at + kEntryHeader + 4 + 16 * uint64_t{e.blocks};
    Bytes part, block;
    for (size_t i = 0; i < e.sizes.size(); at += e.sizes[i], ++i) {
        const uint64_t begin = i * uint64_t{e.block}, end = std::min(begin + e.block, e.size);
        if (end <= from) continue;
        if (begin >= from + size) break;
        if (begin >= end || e.sizes[i] > kMostFile || !read_at(at, e.sizes[i], part)) return name + " is not readable";
        const uint64_t a = std::max(begin, from), b = std::min(end, from + size);
        const bool straight = a == begin && b == end;  // a whole block goes where it belongs
        if (!straight) block.resize(static_cast<size_t>(end - begin));
        uint8_t* to = straight ? out.data() + (begin - from) : block.data();
        // The arguments after the sizes: safe with broken data, no CRC, quiet, no window, no callback, its own memory,
        // both of its phases.
        const int64_t n = static_cast<int64_t>(end - begin);
        if (unpack_(part.data(), e.sizes[i], to, n, 1, 0, 0, nullptr, 0, nullptr, nullptr, nullptr, 0, 3) != n)
            return name + " does not unpack: the game's files may be damaged";
        if (!straight) std::memcpy(out.data() + (a - from), block.data() + (a - begin), static_cast<size_t>(b - a));
    }
    const uint64_t reach = e.sizes.size() * uint64_t{e.block};
    return reach >= from + size ? "" : name + " unpacks to another size";
}

std::string Pak::load_oodle() {
    oodle_ = LoadLibraryExW(oodle_path_.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!oodle_) return failed("the game's oo2core_8_win64.dll does not load");
    unpack_ = reinterpret_cast<Unpack>(reinterpret_cast<void*>(GetProcAddress(oodle_, "OodleLZ_Decompress")));
    return unpack_ ? "" : "the game's oo2core_8_win64.dll has no OodleLZ_Decompress";
}

}  // namespace sampde::gamepak
