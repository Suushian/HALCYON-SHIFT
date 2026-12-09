#pragma once
#include <memory>
#include <vector>

namespace halcyon {
// Development adapter for the MIT-licensed Signalsmith engine. The separate
// Precision VST3 is experimental: realtime, host and listening validation
// remain necessary.
class PrecisionPitch {
public:
    PrecisionPitch();
    ~PrecisionPitch();
    PrecisionPitch(const PrecisionPitch&) = delete;
    PrecisionPitch& operator=(const PrecisionPitch&) = delete;
    void prepare(int sampleRate, int channels, float semitones, bool formant);
    void reset(float semitones, bool formant) noexcept;
    // Only while processing is stopped; frees the analysis engine and buffers.
    void release() noexcept;
    void process(const float* const* input, float* const* output, int samples,
                 float semitones, bool formant) noexcept;
    int latencySamples() const noexcept { return latency_; }
    float currentPitch() const noexcept { return currentPitch_; }
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    static constexpr int blockSize = 256;
    int channels_ = 0, rate_ = 48000, position_ = 0, latency_ = 0;
    float currentPitch_ = 0;
    bool formant_ = false;
    std::vector<std::vector<float>> input_, output_;
    const float* inputs_[2]{};
    float* outputs_[2]{};
};
}
