#pragma once
#include "PrecisionStereoPitch.h"
#include "StereoLinkPitch.h"
#include <memory>

namespace halcyon {
// Offline lifecycle experiment, not connected to the VST3. Only one engine
// runs or remains allocated after prepare. The caller MUST stop processing and
// all other access before prepare/release; selection is NOT automatable.
// A host adapter must separately handle latency notification, state restore,
// project compatibility, and audible transitions before this can be shipped.
class SelectablePitch {
public:
    enum class Engine { standard, precision };
    void prepare(int rate, int channels, float pitch, bool formant, bool linked, Engine engine);
    void release() noexcept;
    void reset(float pitch, bool formant, bool linked) noexcept;
    void process(const float* const* input, float* const* output, int samples,
                 float pitch, bool formant, bool linked) noexcept;
    int latencySamples() const noexcept;
    unsigned diagnosticCount() const noexcept;
    bool isPrepared() const noexcept { return standard_ || precision_; }
    Engine engine() const noexcept { return selected_; }
private:
    Engine selected_ = Engine::standard;
    std::unique_ptr<StereoLinkPitch> standard_;
    std::unique_ptr<PrecisionStereoPitch> precision_;
};
}
