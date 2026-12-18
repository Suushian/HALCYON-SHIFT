#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/StereoLinkPitch.h"
#include "dsp/PitchDetector.h"
#include "dsp/TransientMode.h"
#include "dsp/Character.h"
#include "ui/WaveformHistory.h"
#include "ui/PeakMeter.h"
#include <array>
#include <vector>

class HalcyonProcessor final : public juce::AudioProcessor, private juce::Timer {
public:
    HalcyonProcessor();
    ~HalcyonProcessor() override;
    const juce::String getName() const override {
        return "HALCYON SHIFT";
    }
    void prepareToPlay(double sampleRate, int maxBlockSize) override;
    void releaseResources() override;
    // Only signal here: hosts may request reset from a different thread.
    void reset() override { resetRequested.store(true, std::memory_order_release); }
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return tailSeconds.load(std::memory_order_relaxed); }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;
    // Preset I/O is for the message thread only, never the audio callback.
    bool savePresetFile(const juce::File& file);
    bool loadPresetFile(const juce::File& file);
    bool applyPresetData(const void* data, int size);
    juce::AudioProcessorValueTreeState& getParametersState() noexcept { return parameters; }
    unsigned getEngineDiagnosticCount() const noexcept { return pitchEngine.diagnosticCount(); }
    // Latest input pitch estimate (safe from the message thread).
    halcyon::PitchDetector::Reading getDetectedPitch() const noexcept { return pitchDetector.reading(); }
    halcyon::PitchDetector::Key getDetectedKey() const noexcept { return pitchDetector.keyReading(); }
    float takeInputPeak() noexcept { return inputPeak.take(); }
    const halcyon::ui::WaveformHistory& getWaveformHistory() const noexcept { return waveform; }
    // Editors attach/detach on the message thread. The callback remains the
    // sole waveform writer and skips capture when no editor is alive.
    void waveformViewerOpened() noexcept {
        if (waveformViewers.fetch_add(1, std::memory_order_acq_rel)==0)
            waveformGeneration.fetch_add(1, std::memory_order_release);
    }
    void waveformViewerClosed() noexcept { waveformViewers.fetch_sub(1, std::memory_order_acq_rel); }
    float takeOutputPeak() noexcept { return outputPeak.take(); }
    bool isAudioConfigurationSupported() const noexcept { return configurationSupported.load(std::memory_order_relaxed); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void render(juce::AudioBuffer<float>&, bool hostBypass) noexcept;
    // Message thread: builds the apart Stereo Link engine on first use so a
    // default linked instance never allocates a second shifter.
    void timerCallback() override;
    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* input;
    std::atomic<float>* output;
    std::atomic<float>* bypass;
    std::atomic<float>* pitch;
    std::atomic<float>* fine;
    std::atomic<float>* mix;
    std::atomic<float>* character;
    std::atomic<float>* formant;
    std::atomic<float>* stereoWidth;
    std::atomic<float>* mode;
    std::atomic<float>* stereoLink;
    juce::SmoothedValue<float> inputGain, outputGain, bypassMix, mixValue, characterValue, widthValue;
    halcyon::StereoLinkPitch pitchEngine;
    halcyon::PitchDetector pitchDetector;
    halcyon::TransientMode transientMode;
    halcyon::Character characterStage;
    static constexpr int chunkSize = 512;
    std::array<std::array<float, chunkSize>, 2> rawBuffer{}, trimBuffer{}, wetBuffer{};
    std::array<std::vector<float>, 2> rawDelay, trimDelay;
    int delayWrite = 0, delayLength = 0, preparedChannels = 0;
    halcyon::ui::WaveformHistory waveform;
    static_assert(std::atomic<unsigned>::is_always_lock_free, "waveform viewer state must not lock");
    std::atomic<unsigned> waveformViewers{0}, waveformGeneration{0};
    unsigned seenWaveformGeneration = 0;
    halcyon::ui::PeakMeter inputPeak, outputPeak;
    std::atomic<bool> configurationSupported{false};
    std::atomic<int> preparedSampleRate{0};
    bool apartUnavailable = false;
    std::atomic<bool> resetRequested{false};
    std::atomic<double> tailSeconds{0.5};
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HalcyonProcessor)
};
