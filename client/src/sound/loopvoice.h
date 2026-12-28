#pragma once

#include <memory>
#include "sound/clip.h"

namespace sampde::sound {
class LoopVoice {
public:
    LoopVoice();
    ~LoopVoice();
    LoopVoice(const LoopVoice&) = delete;
    LoopVoice& operator=(const LoopVoice&) = delete;
    bool start(PcmClip clip);
    void update(float volume, float pitch);
    void stop();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
