#pragma once

#include "PitchSlew.h"
#include <memory>
#include <vector>

namespace RubberBand { class RubberBandLiveShifter; }
namespace halcyon {
class EngineLogger;
// Experimental adapter, not yet a release-ready engine. Construction and
// prepare may allocate. process is designed for the audio thread; the caller
// supplies a snapshot of parameters and non-overlapping input/output buffers.
class RealtimePitch {
public:
    RealtimePitch();
    ~RealtimePitch();
    RealtimePitch(const RealtimePitch&) = delete;
    RealtimePitch& operator=(const RealtimePitch&) = delete;
    void prepare(int sampleRate, int channels, float semitones = 0, bool preserveFormant = false,
                 bool mediumWindow = false, bool stereoLinked = true, int initialBlockPhase = 0);
    // Call only on the processing thread or while processing is stopped.
    // Uses preallocated scratch in the patched Rubber Band build.
    void reset(float semitones, bool preserveFormant) noexcept;
    // Called only while processing is stopped, e.g. stereo-to-mono prepare.
    void release() noexcept;
    void process(const float* const* input, float* const* output, int samples,
                 float semitones, bool preserveFormant) noexcept;
    int latencySamples() const noexcept { return latency_; }
    int engineBlockSize() const noexcept { return blockSize_; }
    unsigned diagnosticCount() const noexcept;
    int maxReturnToZeroSamples() const noexcept { return slew_.maxReturnToZeroSamples(); }
    int returnToZeroSamples(float fromSemitones) const noexcept { return slew_.returnToZeroSamples(fromSemitones); }
private:
    std::shared_ptr<EngineLogger> logger_;
    std::unique_ptr<RubberBand::RubberBandLiveShifter> engine_;
    int channels_ = 0, blockSize_ = 0, position_ = 0, latency_ = 0, maxEngineDelay_ = 0;
    int initialPhase_ = 0;
    int write_ = 0, ringSize_ = 0, currentTap_ = 0, previousTap_ = 0, fadeRemaining_ = 0;
    float lastPitch_ = 0;
    PitchSlew slew_;
    bool lastFormant_ = false;
    std::vector<std::vector<float>> blockIn_, blockOut_, delay_;
    const float* inPointers_[2]{};
    float* outPointers_[2]{};
};
}
