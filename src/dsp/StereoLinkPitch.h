#pragma once
#include "RealtimePitch.h"
#include <array>
#include <vector>

namespace halcyon {
// Two continuously warm short-window engines support seamless selection of
// Rubber Band's linked (mid/side) or apart (left/right) processing. Mono only
// needs one engine. Prepare/reset and process obey RealtimePitch's threading
// contract; no construction happens on the processing thread.
class StereoLinkPitch {
public:
    void prepare(int sampleRate, int channels, float semitones, bool formant, bool linked);
    void reset(float semitones, bool formant, bool linked) noexcept;
    void process(const float* const* input, float* const* output, int samples,
                 float semitones, bool formant, bool linked) noexcept;
    int latencySamples() const noexcept { return latency_; }
    unsigned diagnosticCount() const noexcept { return engines_[0].diagnosticCount() + engines_[1].diagnosticCount(); }
private:
    static constexpr int chunkSize = 512;
    std::array<RealtimePitch,2> engines_;
    std::array<std::array<std::array<float,chunkSize>,2>,2> wet_{};
    std::array<std::array<std::vector<float>,2>,2> alignment_;
    std::array<int,2> alignLength_{}, alignWrite_{};
    // Fixed-latency input used only for transparent zero-pitch operation.
    std::array<std::vector<float>,2> unityDelay_;
    int unityWrite_ = 0, unityLength_ = 0, unityWait_ = 0, unityRamp_ = 1;
    float unityMix_ = 0;
    bool zeroTarget_ = false;
    int channels_ = 0, variants_ = 0, latency_ = 0;
    int rampLength_ = 1, rampRemaining_ = 0;
    float apart_ = 0, target_ = 0, step_ = 0;
};
}
