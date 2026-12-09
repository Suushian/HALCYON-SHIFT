#include "PluginEditor.h"
#include <cmath>

namespace {
const auto amber = juce::Colour(0xffffbc62);
const auto cream = juce::Colour(0xffe1d3c4);
void setupKnob(juce::Slider& s, double defaultValue, const juce::String& suffix, const juce::String& tip) {
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 22);
    s.setTextValueSuffix(suffix);
    s.setDoubleClickReturnValue(true, defaultValue);
    s.setTooltip(tip);
}
}
HalcyonLook::HalcyonLook() {
    setColour(juce::Slider::textBoxTextColourId, amber);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff111213));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff464544));
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff111213));
    setColour(juce::ComboBox::textColourId, cream);
    setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff777876));
    setColour(juce::TextButton::buttonColourId, juce::Colour(0xff252627));
    setColour(juce::TextButton::textColourOffId, cream);
    setColour(juce::ToggleButton::textColourId, cream);
    setColour(juce::ToggleButton::tickColourId, amber);
    setColour(juce::ToggleButton::tickDisabledColourId, juce::Colours::grey);
}
void HalcyonLook::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                   float position, float start, float end, juce::Slider&) {
    const float side = float(juce::jmin(width,height))-14.0f;
    if (side <= 0) return;
    const float cx = float(x)+width*0.5f, cy = float(y)+height*0.5f;
    const float radius = side*0.5f;
    const juce::Rectangle<float> outer(cx-radius,cy-radius,side,side);
    for (int i=0;i<=32;++i) {
        const float angle=start+(end-start)*float(i)/32.0f;
        const float inner=radius+1.5f, outerTick=radius+(i%4==0?8.0f:5.0f);
        g.setColour(cream.withAlpha(i%4==0?0.75f:0.35f));
        g.drawLine(cx+std::sin(angle)*inner,cy-std::cos(angle)*inner,
                   cx+std::sin(angle)*outerTick,cy-std::cos(angle)*outerTick,0.8f);
    }
    g.setColour(juce::Colour(0xff090a0b)); g.fillEllipse(outer);
    auto face=outer.reduced(radius*0.12f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff5d5c5a),face.getX(),face.getY(),
                                          juce::Colour(0xff111213),face.getRight(),face.getBottom(),false));
    g.fillEllipse(face);
    g.setColour(juce::Colours::black.withAlpha(0.75f)); g.drawEllipse(face,1.5f);
    const float angle=start+position*(end-start);
    const float r0=radius*0.46f, r1=radius*0.65f;
    g.setColour(amber.withAlpha(0.25f));
    g.drawLine(cx+std::sin(angle)*r0,cy-std::cos(angle)*r0,cx+std::sin(angle)*r1,cy-std::cos(angle)*r1,7.0f);
    g.setColour(amber); g.drawLine(cx+std::sin(angle)*r0,cy-std::cos(angle)*r0,
                                   cx+std::sin(angle)*r1,cy-std::cos(angle)*r1,3.0f);
}
HalcyonEditor::HalcyonEditor(HalcyonProcessor& p) : AudioProcessorEditor(p), processor(p) {
    setLookAndFeel(&look);
    setupKnob(pitch,0," st","Transpose in semitones; double-click to reset.");
    setupKnob(fine,0," ct","Fine adjustment in cents.");
    setupKnob(mix,100," %","Blend between latency-aligned dry and wet signals.");
    setupKnob(character,25," %","Wet saturation: higher values add harmonics and can increase level. Set to zero for neutral colour.");
    setupKnob(input,0," dB","Input gain before the pitch engine.");
    setupKnob(output,0," dB","Output gain after the mix.");
    setupKnob(stereo,100," %","Wet stereo width: 0% mono, 100% unchanged, 200% wider. Mono input is unchanged.");
    for(auto* slider:{&pitch,&fine,&mix,&character,&input,&output,&stereo}) addAndMakeVisible(*slider);
    formant.setTooltip("Experimental vocal formant preservation.");
    bypass.setTooltip("When checked, only latency-aligned untrimmed input is heard.");
#if defined(HALCYON_PRECISION_ENGINE)
    stereoLink.setTooltip("Linked shares spectral analysis; unchecked processes left and right independently. No effect for mono. Experimental.");
#else
    stereoLink.setTooltip("Linked uses mid/side coherence; unchecked processes left and right apart. No effect for mono. Experimental and CPU intensive.");
#endif
    addAndMakeVisible(formant); addAndMakeVisible(bypass); addAndMakeVisible(stereoLink);
    mode.addItem("NEUTRAL",1); mode.addItem("SOFT",2); mode.addItem("PUNCH",3);
    mode.setTooltip("Wet transient shaping after pitch: neutral, soften or accent. Experimental; no transient reconstruction.");
    addAndMakeVisible(mode);
    loadPreset.setTooltip("Load a HALCYON preset file.");
    savePreset.setTooltip("Save the current parameters to a HALCYON preset file.");
    loadPreset.onClick = [this] { choosePreset(false); };
    savePreset.onClick = [this] { choosePreset(true); };
    addAndMakeVisible(loadPreset); addAndMakeVisible(savePreset);
    presetStatus.setColour(juce::Label::textColourId, cream.withAlpha(0.8f));
    presetStatus.setFont(juce::Font(11.0f));
    presetStatus.setJustificationType(juce::Justification::centredRight);
    presetStatus.setText("USER PRESETS",juce::dontSendNotification);
    addAndMakeVisible(presetStatus);
    auto& state=processor.getParametersState();
    pitchAttach=std::make_unique<SliderAttach>(state,"pitch",pitch);
    fineAttach=std::make_unique<SliderAttach>(state,"fine",fine);
    mixAttach=std::make_unique<SliderAttach>(state,"mix",mix);
    characterAttach=std::make_unique<SliderAttach>(state,"character",character);
    inputAttach=std::make_unique<SliderAttach>(state,"input",input);
    outputAttach=std::make_unique<SliderAttach>(state,"output",output);
    stereoAttach=std::make_unique<SliderAttach>(state,"stereo_width",stereo);
    formantAttach=std::make_unique<ButtonAttach>(state,"formant",formant);
    bypassAttach=std::make_unique<ButtonAttach>(state,"bypass",bypass);
    stereoLinkAttach=std::make_unique<ButtonAttach>(state,"stereo_link",stereoLink);
    modeAttach=std::make_unique<ComboAttach>(state,"mode",mode);
    setSize(760,520); startTimerHz(30);
}
HalcyonEditor::~HalcyonEditor() { stopTimer(); setLookAndFeel(nullptr); }
void HalcyonEditor::resized() {
    pitch.setBounds(283,107,194,194);
    mix.setBounds(559,137,112,112);
    character.setBounds(559,273,112,112);
    stereoLink.setBounds(61,277,170,25);
    formant.setBounds(61,307,170,25);
    mode.setBounds(61,361,170,26);
    fine.setBounds(180,423,78,78);
    input.setBounds(273,423,78,78);
    output.setBounds(366,423,78,78);
    stereo.setBounds(459,423,78,78);
    bypass.setBounds(585,447,125,26);
    presetStatus.setBounds(346,21,210,24);
    loadPreset.setBounds(568,21,72,25);
    savePreset.setBounds(646,21,72,25);
}
void HalcyonEditor::drawMeter(juce::Graphics& g,int x,int y,float level) {
    g.setColour(juce::Colour(0xff101112)); g.fillRoundedRectangle(float(x),float(y),14,124,3);
    const float db=juce::Decibels::gainToDecibels(level,-60.0f);
    const int lit=juce::jlimit(0,12,int((db+60.0f)/60.0f*12.0f+0.5f));
    for(int i=0;i<12;++i) {
        g.setColour(i<lit ? amber.withAlpha(0.94f) : juce::Colour(0xff3e352a));
        g.fillRoundedRectangle(float(x+3),float(y+112-i*9),8,6,1.0f);
    }
}
void HalcyonEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff141516));
    juce::Rectangle<float> panel(7,7,746,506);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff454648),0,0,juce::Colour(0xff1d1e20),0,520,false));
    g.fillRoundedRectangle(panel,14);
    g.setColour(juce::Colour(0xff777876)); g.drawRoundedRectangle(panel,14,2);
    g.setColour(juce::Colour(0xff1a1b1d)); g.fillRect(12,64,736,2);
    g.setColour(juce::Colour(0xff151617)); g.fillRect(12,402,736,105);
    g.setColour(juce::Colour(0xff666565)); g.drawHorizontalLine(402,12,748);
    g.setColour(cream); g.setFont(juce::Font(21.0f)); g.drawText("HALCYON SHIFT",39,20,310,27,juce::Justification::centredLeft);
    g.setColour(cream.withAlpha(0.65f)); g.setFont(juce::Font(11.0f));
#if defined(HALCYON_PRECISION_ENGINE)
    g.drawText("PRECISION ENGINE  /  DEVELOPMENT",40,44,270,15,juce::Justification::centredLeft);
#else
    g.drawText("PITCH SHIFTER  /  DEVELOPMENT",40,44,270,15,juce::Justification::centredLeft);
#endif
    g.drawText("PITCH",283,82,194,20,juce::Justification::centred);
    g.drawText("MIX",559,114,112,20,juce::Justification::centred);
    g.drawText("CHARACTER",550,249,130,20,juce::Justification::centred);
    g.drawText("TRANSIENT MODE",61,340,170,18,juce::Justification::centredLeft);
    g.drawText("IN",91,113,30,16,juce::Justification::centred);
    g.drawText("OUT",130,113,30,16,juce::Justification::centred);
    g.drawText("FINE",180,404,78,18,juce::Justification::centred);
    g.drawText("INPUT",273,404,78,18,juce::Justification::centred);
    g.drawText("OUTPUT",366,404,78,18,juce::Justification::centred);
    g.drawText("STEREO",459,404,78,18,juce::Justification::centred);
    drawMeter(g,100,135,inMeter); drawMeter(g,139,135,outMeter);
    g.setColour(cream.withAlpha(0.5f)); g.setFont(juce::Font(10.0f));
#if defined(HALCYON_PRECISION_ENGINE)
    g.drawText("PRECISION / NO ENGINE DIAGNOSTICS",250,332,260,18,juce::Justification::centred);
#else
    if (engineWarnings > 0) {
        g.setColour(amber);
        g.drawText("ENGINE WARNINGS: " + juce::String(engineWarnings),284,332,192,18,juce::Justification::centred);
    } else {
        g.drawText("EXPERIMENTAL ENGINE",284,332,192,18,juce::Justification::centred);
    }
#endif
    g.drawText("Pitch and formant quality are under evaluation",240,351,280,18,juce::Justification::centred);
}
void HalcyonEditor::timerCallback() {
    inMeter=std::max(processor.takeInputPeak(),inMeter*0.85f);
    outMeter=std::max(processor.takeOutputPeak(),outMeter*0.85f);
    const auto warnings = processor.getEngineDiagnosticCount();
    if (warnings != engineWarnings) { engineWarnings = warnings; repaint(280,330,200,24); }
    repaint(80,130,90,135);
}

void HalcyonEditor::choosePreset(bool save) {
    if (presetDialogOpen) return;
    const auto home=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    presetChooser=std::make_unique<juce::FileChooser>(save ? "Save HALCYON preset" : "Load HALCYON preset",
                                                      save ? home.getChildFile("Preset.hspreset") : home, "*.hspreset");
    presetDialogOpen=true;
    const int flags = (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                            : juce::FileBrowserComponent::openMode) | juce::FileBrowserComponent::canSelectFiles;
    juce::Component::SafePointer<HalcyonEditor> safe(this);
    presetChooser->launchAsync(flags, [safe, save](const juce::FileChooser& chooser) {
        if (auto* editor=safe.getComponent()) {
            editor->presetDialogOpen=false;
            auto file=chooser.getResult();
            if (file == juce::File{}) return; // Cancel leaves state unchanged.
            if (save && !file.hasFileExtension("hspreset")) {
                // Avoid silently overwriting a different file after the
                // chooser has already checked the unmodified name.
                editor->presetStatus.setText("USE .hspreset", juce::dontSendNotification);
                return;
            }
            const bool ok = save ? editor->processor.savePresetFile(file) : editor->processor.loadPresetFile(file);
            editor->presetStatus.setText(ok ? (save ? "SAVED: " : "LOADED: ")+file.getFileNameWithoutExtension()
                                            : (save ? "SAVE FAILED" : "INVALID PRESET"), juce::dontSendNotification);
        }
    });
}
