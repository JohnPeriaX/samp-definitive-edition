#include "game/textures.h"

#include <windows.h>

#include <algorithm>
#include <cstring>
#include <new>

#include "game/gamefiles.h"
#include "game/memory.h"
#include "game/offsets.h"
#include "game/ue.h"
#include "hooks.h"
#include "log.h"
#include "ui/png.h"

namespace sampde::textures {
namespace {

struct Level {  // FTexture2DMipMap: its size and its FByteBulkData, as CreateTransient leaves the first one
    int32_t width = 0, height = 0, depth = 0, unused = 0;
    int64_t in_file = -1;
    uint8_t* memory = nullptr;
    int64_t size = 0;
    int64_t at = -1;
    uint32_t flags = 0;  // 0: here in memory, kept: such levels are never streamed
    uint8_t lock = 0, pad[3] = {};
};
static_assert(sizeof(Level) == 0x38);

struct Kind {
    int32_t format;       // EPixelFormat
    int side, bytes;      // of a block
};

constexpr uint8_t kNotProcessed = 0x10;  // bNotOfflineProcessed
constexpr uintptr_t kFault = static_cast<uintptr_t>(-1);

bool kind_of(txd::Format format, Kind& out) {
    switch (format) {
    case txd::Format::BGRA8: out = {2, 1, 4}; return true;
    case txd::Format::BC1: out = {5, 4, 8}; return true;
    case txd::Format::BC2: out = {6, 4, 16}; return true;
    case txd::Format::BC3: out = {7, 4, 16}; return true;
    default: return false;
    }
}

size_t size_of(const Kind& k, int width, int height) {
    return static_cast<size_t>((width + k.side - 1) / k.side) * static_cast<size_t>((height + k.side - 1) / k.side) * static_cast<size_t>(k.bytes);
}

uintptr_t guarded(const Tools& tools, const txd::Image& image) {
    __try {
        return make_with(tools, image);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return kFault;
    }
}

}  // namespace

uintptr_t make_with(const Tools& tools, const txd::Image& image) {
    Kind k{};
    if (!kind_of(image.format, k) || image.width <= 0 || image.height <= 0 || image.width % k.side || image.height % k.side) return 0;
    const size_t line = size_of(k, image.width, k.side), lines = static_cast<size_t>(image.height / k.side);
    const size_t pitch = image.pitch ? image.pitch : line;
    if (pitch < line || image.data.size() < pitch * (lines - 1) + line) return 0;

    const uintptr_t texture = tools.create(image.width, image.height, k.format, 0);
    const uintptr_t data = texture ? mem::field<uintptr_t>(texture, off::kTexturePlatformData) : 0;
    if (!data) return 0;
    auto& levels = mem::field<ue::Array<Level*>>(data, off::kPlatformLevels);
    if (levels.count != 1 || !levels.data || !levels.data[0]) return 0;
    const Level& first = *levels.data[0];
    if (!first.memory || first.width != image.width || first.height != image.height || first.size != static_cast<int64_t>(line * lines)) return 0;
    mem::field<uint8_t>(texture, off::kTextureBits) |= kNotProcessed;
    for (size_t y = 0; y < lines; ++y) memcpy(first.memory + y * line, &image.data[y * pitch], line);

    size_t more = 0;  // whole ones after the first
    while (more < image.levels.size() && (image.width >> more > 1 || image.height >> more > 1) &&
           image.levels[more].size() == size_of(k, std::max(1, image.width >> (more + 1)), std::max(1, image.height >> (more + 1))))
        ++more;
    auto** const list = more ? static_cast<Level**>(tools.allocate((more + 1) * sizeof(Level*))) : nullptr;
    if (list) {
        int32_t count = 0;
        list[count++] = levels.data[0];
        for (size_t i = 0; i < more; ++i) {
            void* const room = tools.allocate(sizeof(Level));
            void* const memory = tools.allocate(image.levels[i].size());
            if (!room || !memory) break;
            Level* const level = new (room) Level;
            level->width = std::max(1, image.width >> (i + 1));
            level->height = std::max(1, image.height >> (i + 1));
            level->memory = static_cast<uint8_t*>(memory);
            level->size = static_cast<int64_t>(image.levels[i].size());
            memcpy(memory, image.levels[i].data(), image.levels[i].size());
            list[count++] = level;
        }
        tools.release(levels.data);
        levels = {list, count, static_cast<int32_t>(more + 1)};
    }
    using Update = void(__fastcall*)(uintptr_t);
    mem::field<Update>(mem::field<uintptr_t>(texture, 0), off::kVtUpdateResource)(texture);
    return texture;
}

uintptr_t make(const txd::Image& image, uintptr_t in_world) {
    static bool direct = hooks::check("UTexture2D::CreateTransient", &mem::at<uint8_t>(off::kFnCreateTransient), off::kSigCreateTransient) &&
                         hooks::check("operator new", &mem::at<uint8_t>(off::kFnMemoryNew), off::kSigMemoryNew);
    if (direct) {
        using Create = uintptr_t(__fastcall*)(int32_t, int32_t, int32_t, uint64_t);
        using Allocate = void*(__fastcall*)(size_t);
        static const Tools tools{mem::fn<Create>(off::kFnCreateTransient), mem::fn<Allocate>(off::kFnMemoryNew), &gamefiles::free_memory};
        const uintptr_t texture = guarded(tools, image);
        if (texture && texture != kFault) return texture;
        direct = false;
        SLOG("textures: a picture of %dx%d %s: they go through the game's importer from now on", image.width, image.height,
             texture ? "failed with an exception" : "was not taken");
    }
    txd::Image plain = image;
    if (!txd::to_bgra(plain)) return 0;
    const std::vector<uint8_t> file = png::encode(plain);
    struct {
        uintptr_t world;
        ue::Array<const uint8_t> file;
        uintptr_t out;
    } p{in_world, {file.data(), static_cast<int32_t>(file.size()), static_cast<int32_t>(file.size())}, 0};
    static_assert(sizeof(p) == 32);
    return !file.empty() && ue::call(ue::default_object("KismetRenderingLibrary"), "ImportBufferAsTexture2D", &p, sizeof(p)) ? p.out : 0;
}

}  // namespace sampde::textures
