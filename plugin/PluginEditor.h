#pragma once
#include "PluginProcessor.h"
#include <array>
#include <memory>

class HalcyonLook final : public juce::LookAndFeel_V4 {
public:
    HalcyonLook();
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawKnob(juce::Graphics&, juce::Rectangle<float>, float angle, bool large) const;
private:
    juce::Image largeKnob, smallKnob;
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
    void setAdvanced(bool show);
    void updatePitchText();
    void drawMeter(juce::Graphics&, int x, int y, float level);
    void drawOutputHistory(juce::Graphics&);
    HalcyonProcessor& processor;
    HalcyonLook look;
    juce::Image panel;
    juce::Slider pitch, fine, mix, character, input, output, stereo;
    juce::ComboBox mode;
    juce::ToggleButton formant, bypass, stereoLink;
    juce::TextButton loadPreset{"LOAD"}, savePreset{"SAVE"}, advanced{"ADVANCED"};
    juce::Label presetStatus, pitchValue;
    std::unique_ptr<juce::FileChooser> presetChooser;
    bool presetDialogOpen = false, advancedOpen = false;
    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttach = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttach> pitchAttach, fineAttach, mixAttach, characterAttach, inputAttach, outputAttach, stereoAttach;
    std::unique_ptr<ButtonAttach> formantAttach, bypassAttach, stereoLinkAttach;
    std::unique_ptr<ComboAttach> modeAttach;
    juce::TooltipWindow tooltips{this, 600};
    std::array<float, 112> outputHistory{};
    size_t historyIndex = 0;
    float inMeter = 0.0f, outMeter = 0.0f;
    unsigned engineWarnings = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HalcyonEditor)
};
