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
    // Time for a move from `semitones` to 0, with two additional blocks for
    // partial boundaries and rounding. Using the real distance instead of the
    // +/-13 st worst case lets a small return settle (and park the engines)
    // much sooner without changing the glide itself.
    int returnToZeroSamples(float semitones) const noexcept {
        const double distance = std::min(std::abs(double(semitones)), 13.0);
        return int(std::ceil(distance * double(rate_) / double(semitonesPerSecond))) + 2*block_;
    }
    int maxReturnToZeroSamples() const noexcept { return returnToZeroSamples(13.0f); }
    float step() const noexcept { return step_; }
private:
    int rate_=48000, block_=512;
    float step_=.25f;
};
}
