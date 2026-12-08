#pragma once
#include "PluginProcessor.h"
#include <memory>

class HalcyonLook final : public juce::LookAndFeel_V4 {
public:
    HalcyonLook();
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

class HalcyonEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit HalcyonEditor(HalcyonProcessor&);
    ~HalcyonEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void choosePreset(bool save);
    void drawMeter(juce::Graphics&, int x, int y, float level);
    HalcyonProcessor& processor;
    HalcyonLook look;
    juce::Slider pitch, fine, mix, character, input, output, stereo;
    juce::ComboBox mode;
    juce::ToggleButton formant{"PRESERVE FORMANTS"}, bypass{"BYPASS"}, stereoLink{"STEREO LINK"};
    juce::TextButton loadPreset{"LOAD"}, savePreset{"SAVE"};
    juce::Label presetStatus;
    std::unique_ptr<juce::FileChooser> presetChooser;
    bool presetDialogOpen = false;
    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttach = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttach> pitchAttach, fineAttach, mixAttach, characterAttach, inputAttach, outputAttach, stereoAttach;
    std::unique_ptr<ButtonAttach> formantAttach, bypassAttach, stereoLinkAttach;
    std::unique_ptr<ComboAttach> modeAttach;
    juce::TooltipWindow tooltips{this, 600};
    float inMeter = 0.0f, outMeter = 0.0f;
    unsigned engineWarnings = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HalcyonEditor)
};
