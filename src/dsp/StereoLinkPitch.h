#pragma once
#include "RealtimePitch.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace halcyon {
// Selection layer over one or two short-window Rubber Band engines:
//
//  * a variant (linked mid/side, or apart L/R) only runs while it carries
//    output weight; once a link crossfade has finished the idle engine is
//    parked, so steady-state stereo uses one engine instead of two;
//  * the apart engine is created on first use (message thread) and published
//    atomically, so a default linked instance never allocates it at all;
//  * at exactly zero pitch, and while the caller declares the wet path
//    inaudible (bypass or Mix = 0), every engine is parked and the output is
//    the fixed-latency input delay;
//  * a parked variant is restarted allocation-free on the audio thread and
//    fed for one full latency before it is faded in, so no stale audio or
//    click can reach the output. The dry/replacement signal is the same
//    latency-aligned input for that short window.
//
// All state transitions are driven by sample counts and by parameter
// snapshots, never by host block segmentation, so identical parameter events
// produce identical output at any buffer size. Mono only needs one engine.
// prepare/reset and process obey RealtimePitch's threading contract; no
// construction happens on the processing thread.
class StereoLinkPitch {
public:
    void prepare(int sampleRate, int channels, float semitones, bool formant, bool linked);
    void reset(float semitones, bool formant, bool linked) noexcept;
    // `wetNeeded` is false only when the caller is certain that no wet signal
    // can be heard (fully bypassed or Mix = 0), which allows every engine to
    // be parked. It must stay true through any crossfade.
    void process(const float* const* input, float* const* output, int samples,
                 float semitones, bool formant, bool linked, bool wetNeeded = true) noexcept;

    // Message thread only. Builds the apart engine the first time Stereo Link
    // is turned off, instead of paying for it in every default instance. Safe
    // while audio runs: the engine is published atomically and adopted at the
    // start of the next process() call, nothing is freed here, and the bank's
    // reported latency does not change. Returns false if the request cannot
    // be satisfied (mono, wrong rate, or a latency mismatch); the bank then
    // keeps processing linked.
    bool ensureApartEngine(int sampleRate, int channels, float semitones, bool formant);
    bool hasApartEngine() const noexcept { return apartOwner_ != nullptr; }

    int latencySamples() const noexcept { return latency_; }
    unsigned diagnosticCount() const noexcept;
    // Number of engines currently consuming input; exposed for tests and
    // benchmarks that verify the idle-engine parking behaviour.
    int activeEngineCount() const noexcept;
private:
    RealtimePitch* engine(int variant) const noexcept { return variant == 0 ? linkedEngine_ : apartEngine_; }
    bool buildApart(int sampleRate, int channels, float semitones, bool formant);
    void startVariant(int variant, float semitones, bool formant) noexcept;
    static constexpr int chunkSize = 512;
    // Message-thread ownership. Engines are never destroyed while audio may
    // read them: only prepare() (processing stopped) and the destructor do.
    std::unique_ptr<RealtimePitch> linkedOwner_, apartOwner_;
    std::atomic<RealtimePitch*> linkedPublished_{nullptr}, apartPublished_{nullptr};
    // Audio-thread snapshot of the published pointers.
    RealtimePitch* linkedEngine_ = nullptr;
    RealtimePitch* apartEngine_ = nullptr;
    std::array<std::array<std::array<float,chunkSize>,2>,2> wet_{};
    std::array<std::array<std::vector<float>,2>,2> alignment_;
    std::array<int,2> alignLength_{}, alignWrite_{};
    // Fixed-latency input used only for transparent zero-pitch operation and
    // as the fallback while a variant is restarted.
    std::array<std::vector<float>,2> unityDelay_;
    int unityWrite_ = 0, unityLength_ = 0, unityWait_ = 0, unityRamp_ = 1;
    float unityMix_ = 0;
    bool zeroTarget_ = false;
    int channels_ = 0, variants_ = 0, latency_ = 0, sampleRate_ = 0;
    int rampLength_ = 1, rampRemaining_ = 0;
    float apart_ = 0, target_ = 0, step_ = 0;
    // Per-variant activity: running_ engines receive input; warm_ counts the
    // samples still required before their output is time-aligned and valid.
    std::array<bool,2> running_{};
    std::array<int,2> warm_{};
    bool rampPending_ = false;
    // Bypass/Mix=0 keeps the engines warm briefly so quick A/B comparisons
    // stay instant; only a sustained muted state frees the CPU.
    int parkDelay_ = 0, idle_ = 0;
    // Last non-zero pitch target, used to size the settle window on return.
    float lastPitch_ = 0;
};
}
