#pragma once
#include "RealtimePitch.h"
#include <array>
#include <vector>

namespace halcyon {
// Experimental warm-standby bank: all variants receive the same input, so
// automation can crossfade without constructing an engine on the audio thread.
// Memory/CPU costs and musical quality must be evaluated before shipping.
class PitchVariants {
public:
    void prepare(int sampleRate, int channels, float semitones, bool formant,
                 bool mediumWindow, bool stereoLinked);
    void reset(float semitones, bool formant, bool mediumWindow, bool stereoLinked) noexcept;
    void process(const float* const* input, float* const* output, int samples,
                 float semitones, bool formant, bool mediumWindow, bool stereoLinked) noexcept;
    int latencySamples() const noexcept { return latency_; }
    unsigned diagnosticCount() const noexcept;
    unsigned diagnosticCount(int variant) const noexcept { return variant >= 0 && variant < variants_ ? engines_[variant].diagnosticCount() : 0; }
private:
    struct Ramp {
        float current = 0, target = 0, step = 0;
        int remaining = 0, length = 1;
        void reset(float x) noexcept { current = target = x; step = 0; remaining = 0; }
        void set(float x) noexcept { if (x != target) { target = x; remaining = length; step = (target-current)/float(length); } }
        float next() noexcept { if (remaining && --remaining == 0) current = target; else if (remaining) current += step; return current; }
    };
    static constexpr int chunkSize = 512;
    std::array<RealtimePitch,4> engines_;
    std::array<std::array<std::array<float,chunkSize>,2>,4> wet_{};
    std::array<std::array<std::vector<float>,2>,4> alignment_;
    std::array<int,4> alignLength_{}, alignWrite_{};
    int channels_ = 0, variants_ = 0, latency_ = 0;
    Ramp window_, link_;
};
}
