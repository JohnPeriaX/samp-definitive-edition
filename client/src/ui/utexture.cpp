#include "ui/utexture.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace sampde::utexture {
namespace {

constexpr uint32_t kPackageTag = 0x9E2A83C1;
// FBulkData flags
constexpr uint32_t kPayloadAtEnd = 1u << 0, kCompressed = 1u << 1, kUnused = 1u << 5, kSeparateFile = 1u << 8,
                   kOptional = 1u << 11, kSize64 = 1u << 13;

struct Reader {
    const uint8_t* base;
    size_t size, at = 0;
    bool ok = true;

    bool has(size_t n) {
        if (ok && size - at >= n && at <= size) return true;
        ok = false;
        return false;
    }
    template <typename T>
    T get() {
        T v{};
        if (!has(sizeof(T))) return v;
        std::memcpy(&v, base + at, sizeof(T));
        at += sizeof(T);
        return v;
    }
    std::string text() {
        const int32_t n = get<int32_t>();
        std::string s;
        if (n > 0 && n < 4096 && has(static_cast<size_t>(n))) {
            s.assign(reinterpret_cast<const char*>(base + at), static_cast<size_t>(n) - 1);
            at += static_cast<size_t>(n);
        } else if (n < 0 && n > -4096 && has(static_cast<size_t>(-n) * 2)) {
            for (int32_t i = 0; i < -n - 1; ++i) s.push_back(static_cast<char>(base[at + 2 * i]));
            at += static_cast<size_t>(-n) * 2;
        } else if (n != 0) {
            ok = false;
        }
        return s;
    }
};

// The name map of the package summary (FPackageFileSummary of UE 4.26).
bool names_of(const uint8_t* data, size_t size, std::vector<std::string>& names) {
    Reader r{data, size};
    if (r.get<uint32_t>() != kPackageTag) return false;
    const int32_t legacy = r.get<int32_t>();
    if (legacy != -4) r.get<int32_t>();  // UE3 version
    r.get<int32_t>();                     // UE4 version
    r.get<int32_t>();                     // licensee version
    const int32_t custom = r.get<int32_t>();
    if (custom < 0 || custom > 1000) return false;
    r.at += static_cast<size_t>(custom) * 20;
    r.get<int32_t>();  // total header size
    r.text();          // folder
    r.get<uint32_t>();  // flags
    const int32_t count = r.get<int32_t>(), offset = r.get<int32_t>();
    if (!r.ok || count <= 0 || count > 100000 || offset <= 0 || static_cast<size_t>(offset) >= size) return false;
    r.at = static_cast<size_t>(offset);
    for (int32_t i = 0; i < count && r.ok; ++i) {
        names.push_back(r.text());
        r.get<uint32_t>();  // its hashes
    }
    return r.ok;
}

bool format_of(const std::string& pf, txd::Format& out, int& bytes_per_block, int& block) {
    block = 4;
    if (pf == "PF_DXT1") out = txd::Format::BC1, bytes_per_block = 8;
    else if (pf == "PF_DXT3") out = txd::Format::BC2, bytes_per_block = 16;
    else if (pf == "PF_DXT5") out = txd::Format::BC3, bytes_per_block = 16;
    else if (pf == "PF_BC5") out = txd::Format::BC5, bytes_per_block = 16;
    else if (pf == "PF_B8G8R8A8") out = txd::Format::BGRA8, bytes_per_block = 4, block = 1;
    else if (pf == "PF_G8") out = txd::Format::BGRA8, bytes_per_block = 1, block = 1;  // widened below
    else return false;
    return true;
}

struct Level {
    int width = 0, height = 0;
    uint64_t at = 0, size = 0;
    bool bulk = false;  // `at` is in the .ubulk, not in the .uexp
};

struct Texture {
    std::string pf;
    txd::Format format = txd::Format::BGRA8;
    int bytes_per_block = 0, block = 4;
    std::vector<Level> levels;  // those the files have, the largest first
};

bool find_levels(const uint8_t* uasset, size_t uasset_size, const uint8_t* uexp, size_t uexp_size, Texture& out, std::string& why) {
    std::vector<std::string> names;
    if (!uasset || !uexp || !names_of(uasset, uasset_size, names)) {
        why = "not a package";
        return false;
    }
    // SerializeCookedPlatformData: the pixel format's FName (8 bytes), an int64 skip offset, then
    // FTexturePlatformData::SerializeCooked: SizeX, SizeY, PackedData and the format again as an FString, easy to find.
    for (size_t at = 32; at + 16 < uexp_size; ++at) {
        int32_t len;
        std::memcpy(&len, uexp + at, 4);
        if (len < 6 || len > 32 || at + 4 + static_cast<size_t>(len) > uexp_size) continue;
        const char* s = reinterpret_cast<const char*>(uexp + at + 4);
        if (std::memcmp(s, "PF_", 3) != 0 || s[len - 1] != 0) continue;
        out.pf.assign(s, static_cast<size_t>(len) - 1);
        int32_t name_index;
        std::memcpy(&name_index, uexp + at - 28, 4);
        if (name_index < 0 || static_cast<size_t>(name_index) >= names.size() || names[name_index] != out.pf) continue;
        Reader r{uexp, uexp_size, at - 12};
        const int32_t width = r.get<int32_t>(), height = r.get<int32_t>();
        const uint32_t packed = r.get<uint32_t>();
        r.text();
        if (packed & (1u << 30)) r.at += 8;  // FOptTexturePlatformData
        r.get<int32_t>();                     // first mip to serialize
        const int32_t mips = r.get<int32_t>();
        if (!format_of(out.pf, out.format, out.bytes_per_block, out.block)) {
            why = out.pf + " is not read here";
            return false;
        }
        if (width <= 0 || height <= 0 || mips <= 0 || mips > 16 || (packed & 0x3FFFFFFF) != 1) {
            why = "not a plain 2D texture";
            return false;
        }
        for (int32_t m = 0; m < mips && r.ok; ++m) {
            r.get<uint32_t>();  // cooked
            const uint32_t flags = r.get<uint32_t>();
            const int64_t count = flags & kSize64 ? r.get<int64_t>() : r.get<int32_t>();
            const int64_t on_disk = flags & kSize64 ? r.get<int64_t>() : r.get<int32_t>();
            const int64_t offset = r.get<int64_t>();
            Level level;
            bool there = false;
            if (!(flags & (kUnused | kOptional | kCompressed)) && count > 0 && on_disk == count) {
                level.size = static_cast<uint64_t>(count);
                if (flags & kSeparateFile) {
                    level.bulk = true;
                    level.at = static_cast<uint64_t>(offset);
                    there = offset >= 0;
                } else if (!(flags & kPayloadAtEnd)) {
                    level.at = r.at;
                    there = r.has(static_cast<size_t>(count));
                    r.at += static_cast<size_t>(count);
                }
            }
            level.width = r.get<int32_t>();
            level.height = r.get<int32_t>();
            r.get<int32_t>();  // depth
            if (!there || !r.ok || level.width <= 0 || level.height <= 0) continue;
            const uint64_t block = static_cast<uint64_t>(out.block), x = (static_cast<uint64_t>(level.width) + block - 1) / block,
                           y = (static_cast<uint64_t>(level.height) + block - 1) / block;
            if (x * y * static_cast<uint64_t>(out.bytes_per_block) == level.size) out.levels.push_back(level);
        }
        if (out.levels.empty()) why = "no level of it is in these files";
        return !out.levels.empty();
    }
    why = "no pixel format found";
    return false;
}

void fill(const Texture& t, const Level& level, const uint8_t* payload, txd::Image& out) {
    out = txd::Image{};
    out.format = t.format;
    out.width = level.width;
    out.height = level.height;
    if (t.pf == "PF_G8") {
        out.pitch = static_cast<uint32_t>(level.width) * 4;
        out.data.resize(static_cast<size_t>(level.size) * 4);
        for (size_t i = 0; i < static_cast<size_t>(level.size); ++i) {
            out.data[i * 4] = out.data[i * 4 + 1] = out.data[i * 4 + 2] = payload[i];
            out.data[i * 4 + 3] = 255;
        }
    } else {
        out.pitch = static_cast<uint32_t>((level.width + t.block - 1) / t.block * t.bytes_per_block);
        out.data.assign(payload, payload + level.size);
    }
    out.alpha = t.format != txd::Format::BC1;
}

}  // namespace

bool parse(const uint8_t* uasset, size_t uasset_size, const uint8_t* uexp, size_t uexp_size, const uint8_t* ubulk,
           size_t ubulk_size, txd::Image& out, std::string& why) {
    Texture t;
    if (!find_levels(uasset, uasset_size, uexp, uexp_size, t, why)) return false;
    if (t.format == txd::Format::BC5) {
        why = t.pf + " is no picture";
        return false;
    }
    for (const Level& level : t.levels) {
        if (level.bulk && (!ubulk || level.at > ubulk_size || level.size > ubulk_size - level.at)) continue;
        fill(t, level, (level.bulk ? ubulk : uexp) + level.at, out);
        return true;
    }
    why = "no level of it is in these files";
    return false;
}

bool levels(const std::vector<uint8_t>& uasset, const std::vector<uint8_t>& uexp, int most, const ReadBulk& bulk,
            txd::Image& out, std::string& why) {
    Texture t;
    if (!find_levels(uasset.data(), uasset.size(), uexp.data(), uexp.size(), t, why)) return false;
    size_t first = 0;
    while (first + 1 < t.levels.size() && (t.levels[first].width > most || t.levels[first].height > most)) ++first;
    // Those in the .ubulk lie one after another: read at once.
    uint64_t from = ~0ull, to = 0;
    for (size_t i = first; i < t.levels.size(); ++i)
        if (t.levels[i].bulk) from = std::min(from, t.levels[i].at), to = std::max(to, t.levels[i].at + t.levels[i].size);
    std::vector<uint8_t> part;
    if (to > from && (to - from > (256u << 20) || !bulk || !bulk(from, to - from, part))) {
        why = "its .ubulk is not readable";
        return false;
    }
    const auto payload = [&](const Level& l) { return l.bulk ? part.data() + (l.at - from) : uexp.data() + l.at; };
    fill(t, t.levels[first], payload(t.levels[first]), out);
    if (t.block == 4)
        for (size_t i = first + 1; i < t.levels.size(); ++i) {
            const Level &a = t.levels[i - 1], &b = t.levels[i];
            if (b.width != std::max(1, a.width / 2) || b.height != std::max(1, a.height / 2)) break;
            out.levels.emplace_back(payload(b), payload(b) + b.size);
        }
    return true;
}

}  // namespace sampde::utexture
