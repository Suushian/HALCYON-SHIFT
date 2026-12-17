#pragma once
#include "PrecisionStereoPitch.h"
#include "StereoLinkPitch.h"
#include <array>
#include <vector>

namespace halcyon {
// Both engines are constructed outside process(), but only the selected bank
// runs in steady state. A requested switch primes the inactive bank on live
// input before crossfading; an aligned delay gives the host one fixed latency.
// This trades higher fixed latency and memory for real-time switching.
class HybridPitch {
public:
    void prepare(int rate,int channels,float pitch,bool formant,bool linked,bool precision);
    void reset(float pitch,bool formant,bool linked,bool precision) noexcept;
    void process(const float* const* input,float* const* output,int samples,
                 float pitch,bool formant,bool linked,bool precision) noexcept;
    int latencySamples() const noexcept { return latency_; }
    unsigned diagnosticCount() const noexcept { return legacy_.diagnosticCount(); }
private:
    static constexpr int chunk=512;
    StereoLinkPitch legacy_;
    PrecisionStereoPitch precision_;
    std::array<std::array<std::array<float,chunk>,2>,2> wet_{};
    std::array<std::array<std::vector<float>,2>,2> alignment_;
    std::array<int,2> ringLength_{},write_{};
    int channels_=0,latency_=0,warmLength_=0,warmRemaining_=0,rampLength_=1;
    int active_=0;
    bool transitioning_=false;
    float blend_=0.f;
};
}
