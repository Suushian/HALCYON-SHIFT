#pragma once
#include "PluginProcessor.h"
#include "ui/Motion.h"
#include <array>
#include <memory>

// Control values and indicators are immediate; only hover feedback animates.
class AnimatedSlider final : public juce::Slider {
public:
    void synchronise() noexcept;
    void advanceAnimation(double seconds) noexcept;
    float visualPosition() noexcept { return float(valueToProportionOfLength(getValue())); }
    float hoverAmount() const noexcept { return hover.value(); }
private:
    halcyon::ui::Motion hover;
};
class AnimatedToggle final : public juce::ToggleButton {
public:
    void synchronise() noexcept;
    void advanceAnimation(double seconds) noexcept;
    float visualState() const noexcept { return getToggleState() ? 1.f : 0.f; }
    float hoverAmount() const noexcept { return hover.value(); }
private:
    halcyon::ui::Motion hover;
};
class AnimatedButton final : public juce::TextButton {
public:
    explicit AnimatedButton(const juce::String& name) : juce::TextButton(name) {}
    void advanceAnimation(double seconds) noexcept;
    float hoverAmount() const noexcept { return hover.value(); }
private:
    halcyon::ui::Motion hover;
};

class HalcyonLook final : public juce::LookAndFeel_V4 {
public:
    HalcyonLook();
    juce::Font font(float height, bool medium = false, float tracking = 0.f) const;
    juce::Rectangle<int> getTooltipBounds(const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int, int) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawKnob(juce::Graphics&, juce::Rectangle<float>, float angle, bool large) const;
private:
    juce::Image largeKnob, smallKnob;
    juce::Typeface::Ptr regularTypeface, mediumTypeface;
    juce::TextLayout tooltipLayout(const juce::String&, float width) const;
};

// Output-history oscilloscope; message-thread only. Audio data comes from a
// bounded, lock-free history owned by the processor, never from host files.
class WaveformDisplay final : public juce::Component, private juce::Timer {
public:
    explicit WaveformDisplay(const halcyon::ui::WaveformHistory& source);
    void paint(juce::Graphics&) override;
    void refresh(double nowMs);
    bool isLive() const noexcept { return live; }
private:
    void timerCallback() override;
    const halcyon::ui::WaveformHistory& source;
    halcyon::ui::WaveformHistory::Snapshot points{};
    std::uint64_t sequence=0, cutoffSequence=0;
    double lastDataMs=0;
    bool live=false;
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
    void repaintDesign(int x, int y, int width, int height);
    // Device-resolution copy of the panel artwork; rebuilding it once avoids
    // rescaling a 900x640 image on every repaint (very costly at high DPI).
    void rebuildScaledPanel();
    HalcyonProcessor& processor;
    HalcyonLook look;
    WaveformDisplay waveform;
    juce::Image panel;
    juce::Image scaledPanel;
    float scaledPanelScale = 0.0f;
    AnimatedSlider pitch, fine, mix, character, input, output, stereo;
    juce::ComboBox mode;
    AnimatedToggle formant, bypass, stereoLink;
    AnimatedButton loadPreset{"LOAD"}, savePreset{"SAVE"}, advanced{"ADVANCED"};
    juce::Label presetStatus, pitchValue, creatorCredit;
    std::unique_ptr<juce::FileChooser> presetChooser;
    bool presetDialogOpen = false, advancedOpen = false;
    using SliderAttach = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttach = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttach = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttach> pitchAttach, fineAttach, mixAttach, characterAttach, inputAttach, outputAttach, stereoAttach;
    std::unique_ptr<ButtonAttach> formantAttach, bypassAttach, stereoLinkAttach;
    std::unique_ptr<ComboAttach> modeAttach;
    juce::TooltipWindow tooltips{this, 600};
    float inMeter = 0.0f, outMeter = 0.0f;
    unsigned engineWarnings = 0;
    bool lastFormantState = false, lastBypassState = false, lastConfigurationSupported = false;
    double lastFrameMs = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HalcyonEditor)
};
