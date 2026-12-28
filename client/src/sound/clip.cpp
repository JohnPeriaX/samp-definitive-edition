#include "sound/clip.h"

#include <algorithm>
#include <cstddef>
#include <fstream>
#include <limits>
#include <utility>

#include "sound/decode.h"

namespace sampde::sound {
namespace {
constexpr size_t kMaxFileBytes = 8 * 1024 * 1024;
constexpr size_t kMaxSamples = 48000 * 2 * 60;

class ClipSink final : public Sink {
public:
    PcmClip clip;
    bool rejected = false;

    bool format(int rate, int channels) override {
        if (rate < 8000 || rate > 48000 || channels < 1 || channels > 2 ||
            (clip.sample_rate && (clip.sample_rate != rate || clip.channels != channels))) {
            rejected = true;
            return false;
        }
        clip.sample_rate = rate;
        clip.channels = channels;
        return true;
    }

    bool write(const int16_t* samples, size_t frames) override {
        if (!samples || !clip.channels || frames > (kMaxSamples - clip.samples.size()) / static_cast<size_t>(clip.channels)) {
            rejected = true;
            return false;
        }
        clip.samples.insert(clip.samples.end(), samples, samples + frames * static_cast<size_t>(clip.channels));
        return true;
    }
};
}

bool decode_clip(const std::filesystem::path& path, PcmClip& result) {
    std::error_code ec;
    const auto bytes = std::filesystem::file_size(path, ec);
    if (ec || !bytes || bytes > kMaxFileBytes) return false;
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    size_t remaining = static_cast<size_t>(bytes);
    const Read read = [&](uint8_t* to, size_t most) {
        const size_t count = std::min(most, remaining);
        input.read(reinterpret_cast<char*>(to), static_cast<std::streamsize>(count));
        const auto got = static_cast<size_t>(input.gcount());
        remaining -= got;
        return got;
    };
    ClipSink sink;
    const Result status = decode(read, sink, [](const std::string&) {});
    if (status != Result::Ended || sink.rejected || sink.clip.samples.empty() || remaining || input.bad()) return false;
    result = std::move(sink.clip);
    return true;
}
}
