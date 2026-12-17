#pragma once
#include "PrecisionPitch.h"
#include "PitchSlew.h"
#include <array>
#include <vector>

namespace halcyon {
// Experimental quality-oriented alternative. Stereo linked uses one stereo
// Signalsmith engine; apart uses two independent mono engines. All are warm
// for realtime switching. This engine has substantially higher latency.
class PrecisionStereoPitch {
public:
    void prepare(int sampleRate,int channels,float pitch,bool formant,bool linked);
    void reset(float pitch,bool formant,bool linked) noexcept;
    void process(const float* const* input,float* const* output,int samples,float pitch,bool formant,bool linked) noexcept;
    int latencySamples() const noexcept { return latency_; }
    // Signalsmith has no diagnostic logger; zero is NOT proof of no errors.
    unsigned diagnosticCount() const noexcept { return 0; }
private:
    static constexpr int chunk=512;
    std::array<PrecisionPitch,3> engines_;
    std::array<std::array<std::array<float,chunk>,2>,2> wet_{};
    std::array<std::vector<float>,2> unityDelay_;
    PitchSlew slew_;
    int channels_=0, latency_=0, unityLength_=0, unityWrite_=0, wait_=0, unityRamp_=1;
    int linkRamp_=1, linkRemaining_=0;
    float unityMix_=0, apart_=0, target_=0, linkStep_=0;
    bool zeroTarget_=false;
};
}
