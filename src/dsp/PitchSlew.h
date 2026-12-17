#pragma once
#include <algorithm>
#include <cmath>

namespace halcyon {
// Keep adapter and bank decisions consistent even for corrupt automation.
inline float safePitch(float semitones) noexcept {
    return std::isfinite(semitones) ? std::clamp(semitones,-13.0f,13.0f) : 0.0f;
}
// Limit pitch movement in semitones per second, rather than per internal
// block: automation has the same time scale at different sample rates.
class PitchSlew {
public:
    static constexpr float semitonesPerSecond = 23.4375f;
    void prepare(int sampleRate, int blockSize) noexcept {
        rate_ = std::max(1, sampleRate);
        block_ = std::max(1, blockSize);
        step_ = semitonesPerSecond * float(block_) / float(rate_);
    }
    float advance(float current, float target) const noexcept {
        return current + std::clamp(target-current,-step_,step_);
    }
    // Conservative time for +/-13 st -> 0, with two additional blocks
    // for partial boundaries and rounding.
    int maxReturnToZeroSamples() const noexcept {
        return int(std::ceil(13.0 * double(rate_) / semitonesPerSecond)) + 2*block_;
    }
    float step() const noexcept { return step_; }
private:
    int rate_=48000, block_=512;
    float step_=.25f;
};
}
