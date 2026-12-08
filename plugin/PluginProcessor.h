#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Development shell only. No pitch shifting or character processing yet.
class HalcyonProcessor final : public juce::AudioProcessor {
public:
    HalcyonProcessor();
    const juce::String getName() const override { return "Halcyon Shift Development"; }
    void prepareToPlay(double sampleRate, int maxBlockSize) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void render(juce::AudioBuffer<float>&, bool hostBypass) noexcept;
    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* input;
    std::atomic<float>* output;
    std::atomic<float>* bypass;
    juce::SmoothedValue<float> inputGain, outputGain, bypassMix;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HalcyonProcessor)
};
