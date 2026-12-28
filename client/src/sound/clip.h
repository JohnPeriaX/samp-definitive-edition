#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace sampde::sound {

struct PcmClip {
    int sample_rate = 0;
    int channels = 0;
    std::vector<int16_t> samples;
};

bool decode_clip(const std::filesystem::path& path, PcmClip& result);

}
