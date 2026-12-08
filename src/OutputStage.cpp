#include "OutputStage.h"
#include <algorithm>
#include <cmath>

namespace halcyon {
namespace {
float safe(float x) noexcept { return std::isfinite(x) ? x : 0.0f; }
float gain(float db) noexcept {
    return std::pow(10.0f, std::clamp(safe(db), -24.0f, 24.0f) / 20.0f);
}
float mixValue(float mix) noexcept { return std::clamp(safe(mix), 0.0f, 1.0f); }
}
void OutputStage::Ramp::reset(float value) noexcept {
    current = target = value;
    step = 0.0f;
    remaining = 0;
}
void OutputStage::Ramp::set(float value, unsigned duration) noexcept {
    if (value == target) return;
    target = value;
    remaining = duration;
    step = (target - current) / static_cast<float>(duration);
}
float OutputStage::Ramp::next() noexcept {
    if (remaining != 0) {
        current += step;
        if (--remaining == 0) current = target;
    }
    return current;
}
void OutputStage::prepare(double sampleRate, const OutputParameters& initial) noexcept {
    // Limit the accepted range to avoid invalid or overflowing ramp lengths.
    if (!std::isfinite(sampleRate) || sampleRate < 1.0 || sampleRate > 768000.0)
        sampleRate = 48000.0;
    rampSamples_ = std::max(1u, static_cast<unsigned>(sampleRate * 0.01));
    outputGain_.reset(gain(initial.outputDb));
    mix_.reset(mixValue(initial.mix));
    bypass_.reset(initial.bypass ? 1.0f : 0.0f);
}
void OutputStage::process(const float* const* rawDry, const float* const* trimmedDry,
                          const float* const* wet,
                          float* const* output, std::size_t channels, std::size_t frames,
                          const OutputParameters& p) noexcept {
    if (channels == 0 || frames == 0 || !rawDry || !trimmedDry || !wet || !output) return;
    outputGain_.set(gain(p.outputDb), rampSamples_);
    mix_.set(mixValue(p.mix), rampSamples_);
    bypass_.set(p.bypass ? 1.0f : 0.0f, rampSamples_);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const float outGain = outputGain_.next();
        const float mix = mix_.next(), bypass = bypass_.next();
        for (std::size_t ch = 0; ch < channels; ++ch) {
            if (!rawDry[ch] || !trimmedDry[ch] || !wet[ch] || !output[ch]) continue;
            const float raw = safe(rawDry[ch][frame]);
            const float processed = (safe(trimmedDry[ch][frame]) * (1.0f - mix) + safe(wet[ch][frame]) * mix) * outGain;
            output[ch][frame] = safe(processed * (1.0f - bypass) + raw * bypass);
        }
    }
}
}
