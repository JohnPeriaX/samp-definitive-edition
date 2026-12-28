#include "sound/loopvoice.h"

#include <windows.h>
#include <xaudio2.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace sampde::sound {
struct LoopVoice::Impl {
    IXAudio2* engine = nullptr;
    IXAudio2MasteringVoice* master = nullptr;
    IXAudio2SourceVoice* voice = nullptr;
    PcmClip clip;
    ~Impl() {
        if (voice) { voice->Stop(); voice->DestroyVoice(); }
        if (master) master->DestroyVoice();
        if (engine) engine->Release();
    }
};
LoopVoice::LoopVoice() = default;
LoopVoice::~LoopVoice() = default;
void LoopVoice::stop() { impl_.reset(); }
bool LoopVoice::start(PcmClip clip) {
    stop();
    if (clip.sample_rate < 8000 || clip.sample_rate > 48000 || clip.channels < 1 || clip.channels > 2 ||
        clip.samples.empty() || clip.samples.size() % clip.channels ||
        clip.samples.size() > std::numeric_limits<UINT32>::max() / sizeof(int16_t)) return false;
    static HMODULE module = LoadLibraryExW(L"XAudio2_9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    using Create = HRESULT(WINAPI*)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR);
    const auto create = module ? reinterpret_cast<Create>(GetProcAddress(module, "XAudio2Create")) : nullptr;
    if (!create) return false;
    auto p = std::make_unique<Impl>();
    p->clip = std::move(clip);
    const size_t channels = static_cast<size_t>(p->clip.channels);
    const size_t frames = p->clip.samples.size() / channels;
    const size_t overlap = std::min(static_cast<size_t>(p->clip.sample_rate * 0.12f), frames / 4);
    if (overlap > 1) {
        for (size_t i = 0; i < overlap; ++i) {
            const float blend = static_cast<float>(i + 1) / static_cast<float>(overlap + 1);
            for (size_t c = 0; c < channels; ++c) {
                const size_t tail = (frames - overlap + i) * channels + c;
                const size_t head = i * channels + c;
                p->clip.samples[tail] = static_cast<int16_t>(std::lround(
                    p->clip.samples[tail] * (1.0f - blend) + p->clip.samples[head] * blend));
            }
        }
        p->clip.samples.erase(p->clip.samples.begin(), p->clip.samples.begin() + overlap * channels);
    }
    if (FAILED(create(&p->engine, 0, XAUDIO2_DEFAULT_PROCESSOR)) ||
        FAILED(p->engine->CreateMasteringVoice(&p->master))) return false;
    WAVEFORMATEX f = {};
    f.wFormatTag = WAVE_FORMAT_PCM;
    f.nChannels = static_cast<WORD>(p->clip.channels);
    f.nSamplesPerSec = static_cast<DWORD>(p->clip.sample_rate);
    f.wBitsPerSample = 16;
    f.nBlockAlign = static_cast<WORD>(f.nChannels * sizeof(int16_t));
    f.nAvgBytesPerSec = f.nSamplesPerSec * f.nBlockAlign;
    if (FAILED(p->engine->CreateSourceVoice(&p->voice, &f, 0, 2.0f))) return false;
    XAUDIO2_BUFFER buffer = {};
    buffer.AudioBytes = static_cast<UINT32>(p->clip.samples.size() * sizeof(int16_t));
    buffer.pAudioData = reinterpret_cast<const BYTE*>(p->clip.samples.data());
    buffer.LoopCount = XAUDIO2_LOOP_INFINITE;
    if (FAILED(p->voice->SetVolume(0.0f)) || FAILED(p->voice->SubmitSourceBuffer(&buffer)) ||
        FAILED(p->voice->Start())) return false;
    impl_ = std::move(p);
    return true;
}
void LoopVoice::update(float volume, float pitch) {
    if (!impl_ || !impl_->voice || !std::isfinite(volume) || !std::isfinite(pitch)) return;
    impl_->voice->SetVolume(std::clamp(volume, 0.0f, 1.0f));
    impl_->voice->SetFrequencyRatio(std::clamp(pitch, 0.5f, 2.0f));
}
}
