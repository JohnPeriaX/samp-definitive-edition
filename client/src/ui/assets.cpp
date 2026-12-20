#include "ui/assets.h"

#include <algorithm>
#include <cstring>

#include "log.h"

namespace sampde::assets {
namespace {

Reader g_reader = nullptr;

template <typename T>
T read_at(const std::vector<uint8_t>& data, size_t at) {
    T v;
    memcpy(&v, data.data() + at, sizeof(v));
    return v;
}

constexpr uint32_t kInline = 0x40;  // EBulkDataFlags: the pixels follow in the same file

}  // namespace

void set_reader(Reader reader) { g_reader = reader; }

std::vector<uint8_t> read(const std::string& path) { return g_reader ? g_reader(path) : std::vector<uint8_t>(); }

bool picture(const std::string& path, txd::Image& out) {
    // FTexturePlatformData in the .uexp: width, height, flags, the name of the pixel format with its length in front,
    // the first mip level and their number; then each level: cooked, flags, elements, bytes, offset, pixels.
    const std::vector<uint8_t> d = read(path + ".uexp");
    static constexpr char kPrefix[] = {'P', 'F', '_'};
    const auto name = std::search(d.begin(), d.end(), std::begin(kPrefix), std::end(kPrefix));
    const size_t at = static_cast<size_t>(name - d.begin());
    if (name == d.end() || at < 16) return false;
    const int32_t length = read_at<int32_t>(d, at - 4);
    if (length < 4 || length > 32 || at + static_cast<size_t>(length) + 32 > d.size()) return false;
    const std::string format(reinterpret_cast<const char*>(d.data() + at), static_cast<size_t>(length) - 1);
    const int32_t width = read_at<int32_t>(d, at - 16), height = read_at<int32_t>(d, at - 12);
    const size_t mip = at + static_cast<size_t>(length) + 8;
    const uint32_t flags = read_at<uint32_t>(d, mip + 4);
    const int32_t bytes = read_at<int32_t>(d, mip + 8);
    const size_t pixels = mip + 24;

    if (width <= 0 || height <= 0 || width > 8192 || height > 8192) return false;
    uint32_t pitch = 0;
    int rows = height;
    if (format == "PF_B8G8R8A8") {
        out.format = txd::Format::BGRA8;
        pitch = static_cast<uint32_t>(width) * 4;
    } else if (format == "PF_DXT1" || format == "PF_DXT5") {
        const bool bc1 = format == "PF_DXT1";
        out.format = bc1 ? txd::Format::BC1 : txd::Format::BC3;
        pitch = static_cast<uint32_t>((width + 3) / 4) * (bc1 ? 8 : 16);
        rows = (height + 3) / 4;
    }
    const size_t size = static_cast<size_t>(pitch) * static_cast<size_t>(rows);
    if (!pitch || !(flags & kInline) || bytes < 0 || static_cast<size_t>(bytes) < size || pixels + size > d.size()) {
        SLOG("assets: %s: %dx%d %s, flags %#x, %d bytes: not shown", path.c_str(), width, height, format.c_str(), flags,
             bytes);
        return false;
    }
    out.name = path.substr(path.find_last_of('/') + 1);
    out.width = width;
    out.height = height;
    out.pitch = pitch;
    out.data.assign(d.begin() + static_cast<std::ptrdiff_t>(pixels), d.begin() + static_cast<std::ptrdiff_t>(pixels + size));
    return true;
}

}  // namespace sampde::assets
