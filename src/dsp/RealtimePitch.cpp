#include "RealtimePitch.h"
#include "AudioSafety.h"
#include <rubberband/RubberBandLiveShifter.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <stdexcept>

namespace halcyon {
// Rubber Band can report internal underflows at log level 0. The default
// logger writes to stderr, which is unsuitable on an audio callback. Count
// diagnostics instead; callers must inspect/report them off the audio thread.
class EngineLogger final : public RubberBand::RubberBandLiveShifter::Logger {
public:
    void log(const char*) override { record(); }
    void log(const char*, double) override { record(); }
    void log(const char*, double, double) override { record(); }
    unsigned count() const noexcept { return count_.load(std::memory_order_relaxed); }
    void latencyBudgetExceeded() noexcept { record(); }
private:
    void record() noexcept { count_.fetch_add(1, std::memory_order_relaxed); }
    static_assert(std::atomic<unsigned>::is_always_lock_free, "diagnostic counter must not lock");
    std::atomic<unsigned> count_{0};
};
unsigned RealtimePitch::diagnosticCount() const noexcept { return logger_ ? logger_->count() : 0; }
RealtimePitch::RealtimePitch() : logger_(std::make_shared<EngineLogger>()) {}
RealtimePitch::~RealtimePitch() = default;
void RealtimePitch::prepare(int rate, int channels, float pitch, bool formant, bool mediumWindow, bool stereoLinked, int initialBlockPhase) {
    if (rate < 8000 || rate > 192000 || channels < 1 || channels > 2)
        throw std::invalid_argument("unsupported sample rate or channel count");
    using S = RubberBand::RubberBandLiveShifter;
    channels_ = channels;
    engine_ = std::make_unique<S>(rate, channels, logger_,
        (stereoLinked ? S::OptionChannelsTogether : S::OptionChannelsApart) |
        (mediumWindow ? S::OptionWindowMedium : S::OptionWindowShort) |
        (formant ? S::OptionFormantPreserved : S::OptionFormantShifted));
    blockSize_ = int(engine_->getBlockSize());
    slew_.prepare(rate, blockSize_);
    initialPhase_ = std::clamp(initialBlockPhase, 0, blockSize_ - 1);
    blockIn_.assign(channels_, std::vector<float>(blockSize_, 0));
    blockOut_.assign(channels_, std::vector<float>(blockSize_, 0));
    for (int ch = 0; ch < channels_; ++ch) {
        inPointers_[ch] = blockIn_[ch].data();
        outPointers_[ch] = blockOut_[ch].data();
    }
    // Warm one block before probing. Until the first shift, every pitch change
    // makes Rubber Band re-measure its resampler delay; without this the
    // 105-step probe spent ~50 ms doing measurements at prepare time.
    engine_->setPitchScale(1.0);
    engine_->shift(inPointers_, outPointers_);
    // Conservative fixed budget; fail instead of silently under-reporting delay.
    // Probe the pitch range before processing and add a conservative margin.
    maxEngineDelay_ = 0;
    for (int cent = -1300; cent <= 1300; cent += 25) {
        engine_->setPitchScale(std::pow(2.0, cent / 1200.0));
        maxEngineDelay_ = std::max(maxEngineDelay_, int(engine_->getStartDelay()));
    }
    maxEngineDelay_ += 256; // margin for small variation after first processing
    latency_ = maxEngineDelay_ + blockSize_;
    lastPitch_ = safePitch(pitch);
    engine_->setPitchScale(std::pow(2.0, lastPitch_/12.0));
    lastFormant_ = formant;
    ringSize_ = maxEngineDelay_ + 1;
    position_ = initialPhase_;
    write_ = fadeRemaining_ = 0;
    delay_.assign(channels_, std::vector<float>(ringSize_, 0));
    // Pre-warm lazily initialized library paths off the audio thread. Reset
    // restores the timeline; the output staging buffers must then be cleared.
    engine_->setFormantOption(S::OptionFormantPreserved);
    engine_->shift(inPointers_, outPointers_);
    engine_->setFormantOption(S::OptionFormantShifted);
    engine_->shift(inPointers_, outPointers_);
    engine_->reset(); // retains the current pitch ratio
    engine_->setFormantOption(formant ? S::OptionFormantPreserved : S::OptionFormantShifted);
    for (auto& block : blockOut_) std::fill(block.begin(), block.end(), 0.0f);
    const int engineDelay = int(engine_->getStartDelay());
    if (engineDelay > maxEngineDelay_) logger_->latencyBudgetExceeded();
    currentTap_ = previousTap_ = std::max(0, maxEngineDelay_ - engineDelay);
}
void RealtimePitch::release() noexcept {
    engine_.reset();
    std::vector<std::vector<float>>().swap(blockIn_);
    std::vector<std::vector<float>>().swap(blockOut_);
    std::vector<std::vector<float>>().swap(delay_);
    channels_ = blockSize_ = latency_ = 0;
    for (int ch=0; ch<2; ++ch) { inPointers_[ch]=nullptr; outPointers_[ch]=nullptr; }
}
void RealtimePitch::reset(float pitch, bool formant) noexcept {
    if (!engine_) return;
    lastPitch_ = safePitch(pitch);
    engine_->setPitchScale(std::pow(2.0, lastPitch_ / 12.0));
    engine_->setFormantOption(formant ? RubberBand::RubberBandLiveShifter::OptionFormantPreserved
                                      : RubberBand::RubberBandLiveShifter::OptionFormantShifted);
    engine_->reset();
    lastFormant_ = formant;
    for (auto& block : blockIn_) std::fill(block.begin(), block.end(), 0.0f);
    for (auto& block : blockOut_) std::fill(block.begin(), block.end(), 0.0f);
    for (auto& ring : delay_) std::fill(ring.begin(), ring.end(), 0.0f);
    position_ = initialPhase_;
    write_ = fadeRemaining_ = 0;
    const int engineDelay = int(engine_->getStartDelay());
    if (engineDelay > maxEngineDelay_) logger_->latencyBudgetExceeded();
    currentTap_ = previousTap_ = std::clamp(maxEngineDelay_ - engineDelay, 0, maxEngineDelay_);
}
void RealtimePitch::process(const float* const* input, float* const* output, int samples,
                            float pitch, bool formant) noexcept {
    if (!engine_ || !input || !output || samples <= 0) return;
    for (int ch = 0; ch < channels_; ++ch) if (!input[ch] || !output[ch]) return;
    const float target = safePitch(pitch);
    for (int i = 0; i < samples; ++i) {
        // Taps and fade are common to all channels. Both tap distances are
        // bounded by ringSize_-1; a single conditional wrap replaces the
        // per-channel integer divisions without changing interpolation.
        int a = write_ - previousTap_, b = write_ - currentTap_;
        if (a < 0) a += ringSize_;
        if (b < 0) b += ringSize_;
        const float t = fadeRemaining_ > 0 ? 1.0f - float(fadeRemaining_) / float(blockSize_) : 1.0f;
        for (int ch = 0; ch < channels_; ++ch) {
            const float sample = input[ch][i];
            blockIn_[ch][position_] = safeAudioSample(sample);
            const float wet = blockOut_[ch][position_];
            delay_[ch][write_] = std::isfinite(wet) ? wet : 0.0f;
            output[ch][i] = delay_[ch][a] * (1.0f - t) + delay_[ch][b] * t;
        }
        if (fadeRemaining_ > 0 && --fadeRemaining_ == 0) previousTap_ = currentTap_;
        if (++write_ == ringSize_) write_ = 0;
        if (++position_ == blockSize_) {
            position_ = 0;
            // Process once before updating pitch to preserve the engine's
            // established initial-shift ordering after reset.
            engine_->shift(inPointers_, outPointers_);
            // Smooth over the same number of seconds at every sample rate;
            // host automation is still observed at internal-block boundaries.
            const float next = slew_.advance(lastPitch_, target);
            if (next != lastPitch_) {
                engine_->setPitchScale(std::pow(2.0, next/12.0));
                lastPitch_ = next;
                const int engineDelay = int(engine_->getStartDelay());
                if (engineDelay > maxEngineDelay_) logger_->latencyBudgetExceeded();
                const int tap = std::clamp(maxEngineDelay_ - engineDelay, 0, maxEngineDelay_);
                if (tap != currentTap_) { previousTap_ = currentTap_; currentTap_ = tap; fadeRemaining_ = blockSize_; }
            }
            if (formant != lastFormant_) {
                engine_->setFormantOption(formant ? RubberBand::RubberBandLiveShifter::OptionFormantPreserved
                                                  : RubberBand::RubberBandLiveShifter::OptionFormantShifted);
                lastFormant_ = formant;
            }
        }
    }
}
}
