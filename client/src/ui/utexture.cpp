#include "ui/utexture.h"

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
    else if (pf == "PF_B8G8R8A8") out = txd::Format::BGRA8, bytes_per_block = 4, block = 1;
    else if (pf == "PF_G8") out = txd::Format::BGRA8, bytes_per_block = 1, block = 1;  // widened below
    else return false;
    return true;
}

}  // namespace

bool parse(const uint8_t* uasset, size_t uasset_size, const uint8_t* uexp, size_t uexp_size, const uint8_t* ubulk,
           size_t ubulk_size, txd::Image& out, std::string& why) {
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
        const std::string pf(s, static_cast<size_t>(len) - 1);
        int32_t name_index;
        std::memcpy(&name_index, uexp + at - 28, 4);
        if (name_index < 0 || static_cast<size_t>(name_index) >= names.size() || names[name_index] != pf) continue;
        Reader r{uexp, uexp_size, at - 12};
        const int32_t width = r.get<int32_t>(), height = r.get<int32_t>();
        const uint32_t packed = r.get<uint32_t>();
        r.text();
        if (packed & (1u << 30)) r.at += 8;  // FOptTexturePlatformData
        r.get<int32_t>();                     // first mip to serialize
        const int32_t mips = r.get<int32_t>();
        txd::Format format;
        int bytes_per_block = 0, block = 4;
        if (!format_of(pf, format, bytes_per_block, block)) {
            why = pf + " is not read here";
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
            const uint8_t* payload = nullptr;
            if (!(flags & (kUnused | kOptional | kCompressed)) && count > 0 && on_disk == count) {
                if (flags & kSeparateFile) {
                    if (ubulk && offset >= 0 && static_cast<uint64_t>(offset + count) <= ubulk_size) payload = ubulk + offset;
                } else if (!(flags & kPayloadAtEnd)) {
                    if (r.has(static_cast<size_t>(count))) payload = uexp + r.at;
                    r.at += static_cast<size_t>(count);
                }
            }
            const int32_t w = r.get<int32_t>(), h = r.get<int32_t>();
            r.get<int32_t>();  // depth
            if (!payload || w <= 0 || h <= 0) continue;
            const size_t blocks_x = (static_cast<size_t>(w) + block - 1) / block,
                         blocks_y = (static_cast<size_t>(h) + block - 1) / block;
            if (blocks_x * blocks_y * bytes_per_block != static_cast<size_t>(count)) continue;
            out = txd::Image{};
            out.format = format;
            out.width = w;
            out.height = h;
            if (pf == "PF_G8") {
                out.pitch = static_cast<uint32_t>(w) * 4;
                out.data.resize(static_cast<size_t>(w) * h * 4);
                for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i) {
                    out.data[i * 4] = out.data[i * 4 + 1] = out.data[i * 4 + 2] = payload[i];
                    out.data[i * 4 + 3] = 255;
                }
            } else {
                out.pitch = static_cast<uint32_t>(blocks_x * bytes_per_block);
                out.data.assign(payload, payload + count);
            }
            out.alpha = format != txd::Format::BC1;
            return true;
        }
        why = "no level of it is in these files";
        return false;
    }
    why = "no pixel format found";
    return false;
}

}  // namespace sampde::utexture
