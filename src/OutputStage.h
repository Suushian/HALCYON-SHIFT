#pragma once

#include <cstddef>

namespace halcyon {
// Immutable for the duration of a process call. The caller is responsible for
// safely transferring automation from the host to the audio thread.
struct OutputParameters {
    float outputDb = 0.0f;
    float mix = 1.0f; // [0, 1]
    bool bypass = false;
};

// Allocation-free output stage. All input buffers must already be aligned to
// the wet engine's reported latency. Wet buffers must include input gain; the
// dry and bypass buffers contain the raw, latency-aligned input. This is not a
// pitch shifter and does not report latency to a host.
class OutputStage {
public:
    void prepare(double sampleRate, const OutputParameters& initial = {}) noexcept;
    void process(const float* const* rawDry, const float* const* trimmedDry,
                 const float* const* wet,
                 float* const* output, std::size_t channels, std::size_t frames,
                 const OutputParameters& parameters) noexcept;

private:
    struct Ramp {
        float current = 0.0f;
        float target = 0.0f;
        float step = 0.0f;
        unsigned remaining = 0;
        void reset(float value) noexcept;
        void set(float value, unsigned duration) noexcept;
        float next() noexcept;
    };
    Ramp outputGain_, mix_, bypass_;
    unsigned rampSamples_ = 1;
};
}
