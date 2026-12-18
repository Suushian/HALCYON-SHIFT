#pragma once
#include "PluginProcessor.h"
#include "ui/Motion.h"
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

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


// Combo box whose popup is replaced by the themed in-editor menu.
class ThemedComboBox final : public juce::ComboBox {
public:
    std::function<void()> onShowPopup;
    void showPopup() override {
        // ComboBox::showPopupIfNotActive() sets its internal menuActive flag
        // before calling here asynchronously. Clear it, otherwise every later
        // click sees an "active" popup and never opens the menu again.
        hidePopup();
        if (onShowPopup) onShowPopup();
        else juce::ComboBox::showPopup();
    }
};

// Themed, animated dropdown. It is an opaque overlay: it snapshots the editor
// once on open, dims it, and fades/scales the panel in from the anchor. The
// highlight bar springs between rows; closing reverses the animation before
// the component is hidden.
class HalcyonMenu final : public juce::Component, private juce::Timer {
public:
    struct Item {
        juce::String text;
        bool checked = false;
        bool separator = false;
        std::function<void()> action;
    };

    explicit HalcyonMenu(HalcyonLook& lookToUse) : look(lookToUse) {
        setComponentID("menu");
        setVisible(false);
        setOpaque(true);
        setWantsKeyboardFocus(true);
    }

    void show(const juce::String& heading, std::vector<Item> newItems,
              juce::Rectangle<int> anchor, int preferredWidth, juce::Component& parent) {
        items = std::move(newItems);
        title = heading;
        setBounds(parent.getLocalBounds());

        // Snapshot the editor before this overlay becomes visible, so the
        // dimmed backdrop is a cheap blit instead of repainting every child.
        const float scale = juce::jmax(1.0f, parent.getDesktopScaleFactor());
        const int w = juce::jmax(1, juce::roundToInt(float(getWidth()) * scale));
        const int h = juce::jmax(1, juce::roundToInt(float(getHeight()) * scale));
        background = juce::Image(juce::Image::ARGB, w, h, true);
        {
            juce::Graphics bg(background);
            bg.addTransform(juce::AffineTransform::scale(scale));
            parent.paintEntireComponent(bg, true);
        }
        backgroundScale = scale;

        const int pad = 8, header = 20, row = 22;
        int rows = 0;
        for (const auto& item : items) rows += item.separator ? 7 : row;
        menuWidth = juce::jlimit(150, 280, preferredWidth);
        menuHeight = pad * 2 + header + rows;
        int x = anchor.getCentreX() - menuWidth / 2;
        int y = anchor.getBottom() + 6;
        openedBelow = true;
        if (y + menuHeight > getHeight() - 6) {
            y = anchor.getY() - menuHeight - 6;
            openedBelow = false;
        }
        x = juce::jlimit(6, juce::jmax(6, getWidth() - menuWidth - 6), x);
        y = juce::jlimit(6, juce::jmax(6, getHeight() - menuHeight - 6), y);
        menuBounds = juce::Rectangle<int>(x, y, menuWidth, menuHeight);

        progress = 0.0f;
        closing = false;
        hovered = -1;
        highlightAlpha = 0.0f;
        highlightY = float(menuBounds.getY() + pad + header);
        parent.addAndMakeVisible(this);
        toFront(false);
        setVisible(true);
        grabKeyboardFocus();
        startTimerHz(60);
        repaint();
    }

    void dismiss(bool immediate = false) {
        if (!isVisible() || closing) return;
        if (immediate) { closeNow(); return; }
        closing = true;
        startTimerHz(60);
    }

private:
    void closeNow() {
        stopTimer();
        setVisible(false);
        background = {};
        if (auto* parent = getParentComponent()) parent->grabKeyboardFocus();
    }

    juce::Rectangle<int> rowBounds(int index) const {
        int y = menuBounds.getY() + 8 + 20;
        for (int i = 0; i < index; ++i) y += items[size_t(i)].separator ? 7 : 22;
        return { menuBounds.getX() + 4, y, menuBounds.getWidth() - 8,
                 items[size_t(index)].separator ? 7 : 22 };
    }

    int indexAt(juce::Point<int> point) const {
        if (!menuBounds.contains(point)) return -1;
        for (int i = 0; i < int(items.size()); ++i)
            if (!items[size_t(i)].separator && rowBounds(i).contains(point)) return i;
        return -1;
    }

    void timerCallback() override {
        const float step = 1.0f / 60.0f;
        if (closing) {
            progress -= step / 0.10f;
            if (progress <= 0.0f) { progress = 0.0f; repaint(); closeNow(); return; }
        } else {
            progress = juce::jmin(1.0f, progress + step / 0.14f);
        }
        const float targetAlpha = hovered >= 0 ? 1.0f : 0.0f;
        highlightAlpha += (targetAlpha - highlightAlpha) * 0.35f;
        if (hovered >= 0)
            highlightY += (float(rowBounds(hovered).getY()) - highlightY) * 0.35f;
        repaint();
        if (!closing && progress >= 1.0f && std::abs(highlightAlpha - targetAlpha) < 0.002f
            && (hovered < 0 || std::abs(highlightY - float(rowBounds(hovered).getY())) < 0.3f)) {
            highlightAlpha = targetAlpha;
            if (hovered >= 0) highlightY = float(rowBounds(hovered).getY());
            stopTimer(); // idle menu costs nothing until the mouse moves
        }
    }

    void paint(juce::Graphics& g) override {
        const float eased = 1.0f - std::pow(1.0f - progress, 3.0f);
        if (background.isValid()) {
            const float inverse = backgroundScale > 0.0f ? 1.0f / backgroundScale : 1.0f;
            g.drawImageTransformed(background, juce::AffineTransform::scale(inverse));
        } else {
            g.fillAll(juce::Colour(0xff111111));
        }
        g.setColour(juce::Colours::black.withAlpha(0.32f * eased));
        g.fillRect(getLocalBounds());

        const auto box = menuBounds.toFloat();
        juce::Graphics::ScopedSaveState state(g);
        g.setOpacity(eased);
        const float scale = 0.96f + 0.04f * eased;
        const float originY = openedBelow ? box.getY() : box.getBottom();
        g.addTransform(juce::AffineTransform::translation(0.0f, (1.0f - eased) * (openedBelow ? -4.0f : 4.0f)));
        g.addTransform(juce::AffineTransform::scale(scale, scale, box.getCentreX(), originY));

        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(box.translated(0.0f, 5.0f), 9.0f);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff2c2823), box.getX(), box.getY(),
                                               juce::Colour(0xff141312), box.getX(), box.getBottom(), false));
        g.fillRoundedRectangle(box, 8.0f);
        g.setColour(juce::Colour(0xff6d5a42));
        g.drawRoundedRectangle(box, 8.0f, 1.0f);

        g.setColour(juce::Colour(0xffffc16b).withAlpha(0.8f));
        g.setFont(look.font(9.0f, true, 0.10f));
        g.drawText(title, box.reduced(12.0f, 0.0f).withY(box.getY() + 7.0f).withHeight(14.0f),
                   juce::Justification::centredLeft, false);
        g.setColour(juce::Colour(0xffb38c58).withAlpha(0.22f));
        g.drawHorizontalLine(juce::roundToInt(box.getY() + 23.0f), box.getX() + 10.0f, box.getRight() - 10.0f);

        if (highlightAlpha > 0.01f) {
            g.setColour(juce::Colour(0xffffc16b).withAlpha(0.16f * highlightAlpha * eased));
            g.fillRoundedRectangle(juce::Rectangle<float>(float(menuBounds.getX() + 4), highlightY,
                                                          float(menuBounds.getWidth() - 8), 21.0f), 4.0f);
        }
        for (int i = 0; i < int(items.size()); ++i) {
            const auto& item = items[size_t(i)];
            const auto rowArea = rowBounds(i);
            if (item.separator) {
                g.setColour(juce::Colour(0xffb38c58).withAlpha(0.18f));
                g.drawHorizontalLine(rowArea.getCentreY(), box.getX() + 12.0f, box.getRight() - 12.0f);
                continue;
            }
            if (item.checked) {
                g.setColour(juce::Colour(0xffffc16b));
                g.fillRoundedRectangle(float(rowArea.getX() + 5), float(rowArea.getCentreY() - 5), 2.5f, 10.0f, 1.2f);
            }
            g.setColour((item.checked ? juce::Colour(0xffffc16b) : juce::Colour(0xffe3d4c3))
                            .withAlpha(item.checked ? 1.0f : 0.9f));
            g.setFont(look.font(11.5f, item.checked, 0.03f));
            g.drawText(item.text, rowArea.withTrimmedLeft(16).withTrimmedRight(10),
                       juce::Justification::centredLeft, false);
        }
    }

public:
    void mouseMove(const juce::MouseEvent& e) override {
        hovered = indexAt(e.getPosition());
        if (!isTimerRunning()) startTimerHz(60);
    }
    void focusLost(FocusChangeType) override { dismiss(); }
    void mouseExit(const juce::MouseEvent&) override {
        hovered = -1;
        if (!isTimerRunning()) startTimerHz(60);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (closing) return;
        if (!menuBounds.contains(e.getPosition())) { dismiss(); return; }
        const int index = indexAt(e.getPosition());
        if (index < 0 || items[size_t(index)].separator) return;
        auto action = items[size_t(index)].action;
        dismiss();
        if (action) action();
    }
    bool keyPressed(const juce::KeyPress& key) override {
        if (key == juce::KeyPress::escapeKey) { dismiss(); return true; }
        const int count = int(items.size());
        if (count == 0) return false;
        if (key == juce::KeyPress::downKey || key == juce::KeyPress::upKey) {
            const int direction = key == juce::KeyPress::downKey ? 1 : -1;
            int index = hovered < 0 ? (direction > 0 ? -1 : count) : hovered;
            for (int step = 0; step < count; ++step) {
                index += direction;
                if (index < 0 || index >= count) break;
                if (!items[size_t(index)].separator) { hovered = index; break; }
            }
            if (!isTimerRunning()) startTimerHz(60);
            return true;
        }
        if (key == juce::KeyPress::returnKey && hovered >= 0 && hovered < count) {
            auto action = items[size_t(hovered)].action;
            dismiss();
            if (action) action();
            return true;
        }
        return false;
    }

private:
    HalcyonLook& look;
    std::vector<Item> items;
    juce::String title;
    juce::Rectangle<int> menuBounds;
    int menuWidth = 0, menuHeight = 0;
    juce::Image background;
    float backgroundScale = 1.0f;
    float progress = 0.0f, highlightAlpha = 0.0f, highlightY = 0.0f;
    int hovered = -1;
    bool closing = false, openedBelow = true;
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


// Live input-pitch readout: note, frequency and cents. It shows the note after
// the plug-in's transpose (input note > output note) so it follows what is
// actually heard; the detector itself always analyses the raw input.
class PitchDisplay final : public juce::Component, private juce::Timer {
public:
    PitchDisplay(HalcyonProcessor& processorToUse, HalcyonLook& lookToUse)
        : processor(processorToUse), look(lookToUse) {
        setComponentID("pitch_display");
        setInterceptsMouseClicks(false, false);
        startTimerHz(30);
    }

    void paint(juce::Graphics& g) override {
        const auto area = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(juce::Colour(0xff121110));
        g.fillRoundedRectangle(area, 4.0f);
        g.setColour(juce::Colour(0xffffc16b).withAlpha(0.22f + 0.55f * flash));
        g.drawRoundedRectangle(area, 4.0f, 0.8f);

        g.setColour(juce::Colour(0xffffc16b).withAlpha(0.85f));
        g.setFont(look.font(7.5f, true, 0.14f));
        g.drawText("PITCH", area.reduced(8.0f, 0.0f).withWidth(34.0f),
                   juce::Justification::centredLeft, false);

        const auto textArea = area.reduced(8.0f, 0.0f).withTrimmedLeft(34.0f);
        if (!valid) {
            g.setColour(juce::Colour(0xffe3d4c3).withAlpha(0.45f));
            g.setFont(look.font(12.5f, true, 0.02f));
            g.drawText(juce::String::fromUTF8("\xe2\x80\x94"), textArea, juce::Justification::centredLeft, false);
        } else {
            const auto input = noteName(reading.midiNote);
            const auto nameWidth = 34.0f;
            g.setColour(juce::Colour(0xffe3d4c3));
            g.setFont(look.font(12.5f, true, 0.02f));
            g.drawText(input, textArea.withWidth(nameWidth), juce::Justification::centredLeft, false);
            if (transpose == 0) {
                auto detail = juce::String(reading.frequency, 1) + " Hz";
                if (std::abs(reading.cents) >= 3.0f)
                    detail += (reading.cents > 0 ? "  +" : "  ") + juce::String(juce::roundToInt(reading.cents)) + "c";
                g.setColour(juce::Colour(0xffe3d4c3).withAlpha(0.72f));
                g.setFont(look.font(8.5f, false, 0.01f));
                g.drawText(detail, textArea.withTrimmedLeft(nameWidth), juce::Justification::centredLeft, false);
            } else {
                g.setColour(juce::Colour(0xffffc16b));
                g.setFont(look.font(10.0f, true, 0.0f));
                g.drawText(">", textArea.withTrimmedLeft(nameWidth).withWidth(18.0f),
                           juce::Justification::centred, false);
                g.setColour(juce::Colour(0xffffc16b));
                g.setFont(look.font(12.5f, true, 0.02f));
                g.drawText(noteName(reading.midiNote + transpose),
                           textArea.withTrimmedLeft(nameWidth + 18.0f),
                           juce::Justification::centredLeft, false);
            }
        }

        if (bar > 0.01f) {
            g.setColour(juce::Colour(0xffffc16b).withAlpha(0.40f));
            g.fillRoundedRectangle(area.getX() + 8.0f, area.getBottom() - 3.0f,
                                   (area.getWidth() - 16.0f) * bar, 1.4f, 0.7f);
        }
    }

private:
    void timerCallback() override {
        const auto next = processor.getDetectedPitch();
        auto& state = processor.getParametersState();
        const bool bypassed = state.getRawParameterValue("bypass")->load() >= 0.5f;
        const float mix = state.getRawParameterValue("mix")->load();
        const float pitch = state.getRawParameterValue("pitch")->load();
        const float fine = state.getRawParameterValue("fine")->load();
        const int nextTranspose = (bypassed || mix <= 0.0f)
            ? 0 : juce::roundToInt(pitch + fine / 100.0f);

        const bool changed = next.valid != valid || next.midiNote != reading.midiNote
                             || nextTranspose != transpose;
        reading = next;
        valid = next.valid;
        transpose = nextTranspose;
        if (changed && valid) flash = 1.0f;
        flash *= 0.90f;
        if (flash < 0.01f) flash = 0.0f;

        const float target = valid ? reading.confidence : 0.0f;
        const float previousBar = bar;
        bar += (target - bar) * 0.35f;
        if (changed || flash > 0.0f || std::abs(bar - previousBar) > 0.001f) repaint();
    }

    static juce::String noteName(int midi) {
        static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        if (midi < 0 || midi > 127) return juce::String::fromUTF8("\xe2\x80\x94");
        return juce::String(names[midi % 12]) + juce::String(midi / 12 - 1);
    }

    HalcyonProcessor& processor;
    HalcyonLook& look;
    halcyon::PitchDetector::Reading reading{};
    int transpose = 0;
    bool valid = false;
    float flash = 0.0f, bar = 0.0f;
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
    void showModeMenu();
    void showPresetMenu();
    // Device-resolution copy of the panel artwork; rebuilding it once avoids
    // rescaling a 900x640 image on every repaint (very costly at high DPI).
    void rebuildScaledPanel();
    HalcyonProcessor& processor;
    HalcyonLook look;
    HalcyonMenu menu{look};
    WaveformDisplay waveform;
    PitchDisplay pitchDisplay{processor, look};
    juce::Image panel;
    juce::Image scaledPanel;
    float scaledPanelScale = 0.0f;
    AnimatedSlider pitch, fine, mix, character, input, output, stereo;
    ThemedComboBox mode;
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
