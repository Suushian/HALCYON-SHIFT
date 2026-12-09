#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>

namespace {
const auto amber = juce::Colour(0xffffc16b);
const auto cream = juce::Colour(0xffe3d4c3);
const auto black = juce::Colour(0xff111111);
void setupKnob(juce::Slider& s, double reset, const juce::String& suffix, const juce::String& tip, bool textBox) {
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                          juce::MathConstants<float>::pi * 2.75f, true);
    s.setTextBoxStyle(textBox ? juce::Slider::TextBoxBelow : juce::Slider::NoTextBox, false, 62, 18);
    s.setTextValueSuffix(suffix);
    s.setDoubleClickReturnValue(true, reset);
    s.setTooltip(tip);
    s.setTitle(tip);
    s.setWantsKeyboardFocus(true);
}
void text(juce::Graphics& g, const juce::String& value, juce::Rectangle<int> bounds, float size, juce::Colour colour=cream) {
    g.setColour(colour); g.setFont(juce::Font(size));
    g.drawText(value, bounds, juce::Justification::centred, true);
}
}
HalcyonLook::HalcyonLook() {
    largeKnob=juce::ImageCache::getFromMemory(BinaryData::large_knob_png, BinaryData::large_knob_pngSize);
    smallKnob=juce::ImageCache::getFromMemory(BinaryData::small_knob_png, BinaryData::small_knob_pngSize);
    setColour(juce::Slider::textBoxTextColourId, amber);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff151515));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff55514c));
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff151515));
    setColour(juce::ComboBox::textColourId, cream);
    setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff5a5550));
    setColour(juce::ComboBox::arrowColourId, amber);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff222222));
    setColour(juce::PopupMenu::textColourId, cream);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff7a512b));
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
}
void HalcyonLook::drawKnob(juce::Graphics& g, juce::Rectangle<float> area, float angle, bool large) const {
    const auto& image=large ? largeKnob : smallKnob;
    if (!image.isValid()) return;
    juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::rotation(angle,area.getCentreX(),area.getCentreY()));
    g.drawImage(image,area,juce::RectanglePlacement::stretchToFit);
}
void HalcyonLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                   float position, float start, float end, juce::Slider& slider) {
    const auto id=slider.getComponentID();
    const bool main=id=="pitch";
    const bool onPanel=id=="pitch" || id=="mix" || id=="character";
    const float size=juce::jmax(0.0f,float(juce::jmin(w,h))*(main ? .845f : onPanel ? .86f : .80f));
    const float cx=float(x)+w*.5f, cy=float(y)+h*.5f;
    if (!onPanel) {
        const float radius=size*.5f;
        for(int i=0;i<=16;++i) {
            const float angle=start+(end-start)*float(i)/16.f;
            g.setColour(cream.withAlpha(i%4==0?.65f:.32f));
            g.drawLine(cx+std::sin(angle)*(radius+3),cy-std::cos(angle)*(radius+3),
                       cx+std::sin(angle)*(radius+7),cy-std::cos(angle)*(radius+7),1.f);
        }
    }
    drawKnob(g,{cx-size*.5f,cy-size*.5f,size,size},start+position*(end-start),main);
}
void HalcyonLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) {
    auto r=b.getLocalBounds().toFloat().reduced(.5f);
    g.setColour(juce::Colour(down ? 0xff37302a : over ? 0xff2d2c2a : 0xff191919));
    g.fillRoundedRectangle(r,4.f);
    g.setColour(juce::Colour(0xff71675d));g.drawRoundedRectangle(r,4.f,1.f);
}
void HalcyonLook::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) {
    text(g,b.getButtonText(),b.getLocalBounds(),10.f,cream);
}
void HalcyonLook::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool) {
    const bool enabled=b.getToggleState();
    if(b.getComponentID()=="formant") {
        auto r=b.getLocalBounds().toFloat().reduced(3.f);
        const float side=juce::jmin(r.getWidth(),r.getHeight());
        drawKnob(g,{r.getCentreX()-side*.5f,r.getCentreY()-side*.5f,side,side},enabled ? .75f : -.75f,false);
        return;
    }
    auto r=b.getLocalBounds().toFloat().reduced(2.f);
    if (b.getComponentID()=="stereo_link") {
        auto pill=r.removeFromLeft(51).withSizeKeepingCentre(49,24);
        g.setColour(juce::Colour(0xff0b0b0b));g.fillRoundedRectangle(pill,12);
        g.setColour(juce::Colour(0xff69615a));g.drawRoundedRectangle(pill,12,1);
        const float cx=enabled?pill.getRight()-12:pill.getX()+12;
        g.setColour(enabled?amber:juce::Colour(0xff6e6a65));g.fillEllipse(cx-7,pill.getCentreY()-7,14,14);
        g.setColour(cream);g.setFont(juce::Font(12.f));
        g.drawText(enabled?"STEREO LINK  ON":"STEREO LINK  OFF",r.toNearestInt(),juce::Justification::centredLeft,true);
        return;
    }
    // A literal bypass switch: illuminated right = bypass on.
    g.setColour(juce::Colour(0xff101010));g.fillRoundedRectangle(r, r.getHeight()*.5f);
    g.setColour(juce::Colour(0xff716b65));g.drawRoundedRectangle(r,r.getHeight()*.5f,1.2f);
    const float cx=enabled?r.getRight()-r.getHeight()*.5f:r.getX()+r.getHeight()*.5f;
    const float cy=r.getCentreY(), radius=r.getHeight()*.30f;
    if(enabled){g.setColour(amber.withAlpha(.2f));g.fillEllipse(cx-radius*1.65f,cy-radius*1.65f,radius*3.3f,radius*3.3f);}
    g.setColour(enabled?amber:juce::Colour(over?0xffb4aaa0:0xff79716a));
    g.fillEllipse(cx-radius,cy-radius,radius*2,radius*2);
}

HalcyonEditor::HalcyonEditor(HalcyonProcessor& p) : AudioProcessorEditor(p), processor(p) {
    panel=juce::ImageCache::getFromMemory(BinaryData::reference_panel_jpg,BinaryData::reference_panel_jpgSize);
    setLookAndFeel(&look);
    pitch.setComponentID("pitch"); mix.setComponentID("mix"); character.setComponentID("character");
    fine.setComponentID("fine"); input.setComponentID("input"); output.setComponentID("output"); stereo.setComponentID("stereo_width");
    formant.setComponentID("formant"); bypass.setComponentID("bypass"); stereoLink.setComponentID("stereo_link");
    mode.setComponentID("mode"); advanced.setComponentID("advanced"); pitchValue.setComponentID("pitch_value");
    loadPreset.setComponentID("preset_load");savePreset.setComponentID("preset_save");
    setupKnob(pitch,0," st","Pitch in semitones. Double-click to reset; edit the numeric display below.",false);
    setupKnob(fine,0," ct","Fine adjustment in cents.",true);
    setupKnob(mix,100," %","Dry/wet mix, latency aligned. Double-click to reset.",false);
    setupKnob(character,25," %","Wet saturation; higher values add harmonics and can raise level.",false);
    setupKnob(input,0," dB","Input gain before the pitch engine.",true);
    setupKnob(output,0," dB","Output gain after the mix.",true);
    setupKnob(stereo,100," %","Stereo width: 0% mono, 100% unchanged, 200% wider.",true);
    for(auto* s:{&pitch,&fine,&mix,&character,&input,&output,&stereo}) addAndMakeVisible(*s);
    formant.setTooltip("Formant preservation is a two-state switch. Click to toggle.");
    formant.setTitle("Preserve formants");
    bypass.setTooltip("Bypass ON passes latency-aligned untrimmed input.");
    bypass.setTitle("Bypass");
#if defined(HALCYON_PRECISION_ENGINE)
    stereoLink.setTooltip("Linked shares stereo analysis; OFF processes channels independently. No effect for mono.");
#else
    stereoLink.setTooltip("Linked uses stereo coherence; OFF processes channels apart. No effect for mono.");
#endif
    stereoLink.setTitle("Stereo Link");
    for(auto* b:{&formant,&bypass,&stereoLink}) { b->setClickingTogglesState(true);addAndMakeVisible(*b); }
    mode.addItem("NEUTRAL",1);mode.addItem("SOFT",2);mode.addItem("PUNCH",3);
    mode.setTooltip("Wet transient shaping after pitch, not separate pitch algorithms.");addAndMakeVisible(mode);
    loadPreset.setTooltip("Load a HALCYON preset.");savePreset.setTooltip("Save a HALCYON preset.");
    loadPreset.onClick=[this]{choosePreset(false);};savePreset.onClick=[this]{choosePreset(true);};
    advanced.setTooltip("Show input, output and Stereo Link controls.");
    advanced.onClick=[this]{setAdvanced(!advancedOpen);};
    addAndMakeVisible(loadPreset);addAndMakeVisible(savePreset);addAndMakeVisible(advanced);
    presetStatus.setColour(juce::Label::textColourId,cream.withAlpha(.8f));
    presetStatus.setFont(juce::Font(10.f));presetStatus.setJustificationType(juce::Justification::centredRight);
    presetStatus.setText("USER PRESETS",juce::dontSendNotification);addAndMakeVisible(presetStatus);
    pitchValue.setColour(juce::Label::textColourId,amber);
    pitchValue.setColour(juce::Label::backgroundColourId,juce::Colour(0xff100e0b));
    pitchValue.setColour(juce::Label::outlineColourId,juce::Colour(0xff51402e));
    pitchValue.setColour(juce::Label::textWhenEditingColourId,amber);
    pitchValue.setColour(juce::Label::backgroundWhenEditingColourId,juce::Colour(0xff100e0b));
    pitchValue.setFont(juce::Font(25.f));pitchValue.setJustificationType(juce::Justification::centred);
    pitchValue.setEditable(true,true,false);pitchValue.setTooltip("Click and type a semitone value from -12 to +12.");
    pitchValue.onTextChange=[this] {
        auto v=pitchValue.getText().trim().upToFirstOccurrenceOf("st",false,true).trim();
        if(v.isNotEmpty() && v.containsOnly("+-0123456789")) pitch.setValue(juce::jlimit(-12,12,v.getIntValue()),juce::sendNotificationSync);
        updatePitchText();
    };
    addAndMakeVisible(pitchValue);
    pitch.onValueChange=[this]{updatePitchText();};
    mix.onValueChange=[this]{repaint(700,287,68,16);};
    character.onValueChange=[this]{repaint(700,470,68,16);};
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
    updatePitchText(); setAdvanced(false);setSize(900,640);startTimerHz(30);
}
HalcyonEditor::~HalcyonEditor() { stopTimer();setLookAndFeel(nullptr); }
void HalcyonEditor::updatePitchText() {
    const int value=juce::roundToInt(pitch.getValue());
    pitchValue.setText((value>0?"+":"")+juce::String(value)+" st",juce::dontSendNotification);
}
void HalcyonEditor::setAdvanced(bool show) {
    advancedOpen=show;advanced.setButtonText(show?"CLOSE":"ADVANCED");
    pitch.setVisible(!show);pitchValue.setVisible(true);
    input.setVisible(show);output.setVisible(show);stereoLink.setVisible(show);
    repaint();
}
void HalcyonEditor::resized() {
    pitch.setBounds(335,107,230,230);pitchValue.setBounds(397,329,106,41);
    mix.setBounds(679,150,110,110);character.setBounds(679,334,110,110);
    formant.setBounds(119,342,94,94);
    mode.setBounds(94,540,145,28);
    fine.setBounds(344,524,70,78);stereo.setBounds(489,524,70,78);
    bypass.setBounds(696,535,78,39);
    input.setBounds(318,131,90,105);output.setBounds(490,131,90,105);
    stereoLink.setBounds(333,264,235,32);
    presetStatus.setBounds(337,23,182,24);
    loadPreset.setBounds(537,23,61,25);savePreset.setBounds(604,23,61,25);advanced.setBounds(671,23,94,25);
}
void HalcyonEditor::drawMeter(juce::Graphics& g,int x,int y,float level) {
    g.setColour(juce::Colour(0xff12100d));g.fillRoundedRectangle(float(x),float(y),16.f,132.f,3.f);
    g.setColour(juce::Colour(0xff55483a));g.drawRoundedRectangle(float(x),float(y),16.f,132.f,3.f,1.f);
    const float db=juce::Decibels::gainToDecibels(level,-60.f);
    const int lit=juce::jlimit(0,12,int((db+60.f)/60.f*12.f+.5f));
    for(int i=0;i<12;++i) {
        g.setColour(i<lit?amber:juce::Colour(0xff493727));
        g.fillRoundedRectangle(float(x+3),float(y+121-i*10),10.f,7.f,1.4f);
    }
}
void HalcyonEditor::drawOutputHistory(juce::Graphics& g) {
    const juce::Rectangle<float> area(329,398,242,68);
    g.setColour(juce::Colour(0xff100e0a));g.fillRoundedRectangle(area,4);
    g.setColour(juce::Colour(0xff796343));g.drawRoundedRectangle(area,4,1);
    g.saveState();g.reduceClipRegion(area.reduced(5).toNearestInt());
    for(int x=335;x<568;x+=5){g.setColour(amber.withAlpha(.055f));g.drawVerticalLine(x,405.f,459.f);}
    for(int y=406;y<462;y+=5){g.setColour(amber.withAlpha(.055f));g.drawHorizontalLine(y,335.f,565.f);}
    const float mid=435.f;
    g.setColour(amber.withAlpha(.88f));
    for(size_t i=0;i<outputHistory.size();++i) {
        const float level=outputHistory[(historyIndex+i)%outputHistory.size()];
        const float half=juce::jlimit(0.f,24.f,24.f*std::sqrt(juce::jlimit(0.f,1.f,level)));
        const float x=336.f+float(i)*2.05f;
        g.drawVerticalLine(int(x),mid-half,mid+half);
    }
    g.restoreState();text(g,"OUTPUT  /  PEAK HISTORY",{335,400,120,12},8.f,cream.withAlpha(.55f));
}
void HalcyonEditor::paint(juce::Graphics& g) {
    g.fillAll(black);
    if(panel.isValid()) g.drawImage(panel,getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);
    // Replace the reference's decorative preset/window controls with real
    // preset and advanced buttons; window management remains with the host.
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff292929),535,14,juce::Colour(0xff1c1c1c),535,57,false));
    g.fillRect(529,15,337,42);
    drawMeter(g,138,132,inMeter);drawMeter(g,173,132,outMeter);
    drawOutputHistory(g);
    text(g,juce::String(mix.getValue(),1)+"%",{700,287,68,14},10.f,amber.withAlpha(.8f));
    text(g,juce::String(character.getValue(),1)+"%",{700,470,68,14},10.f,amber.withAlpha(.8f));
    // The reference's bottom controls are decorative. Rebuild this plate with
    // the real parameter names and states instead of suggesting fake modes.
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff252525),0,491,juce::Colour(0xff111111),0,629,false));
    g.fillRect(10,490,880,135);
    g.setColour(juce::Colour(0xff62605c));g.drawHorizontalLine(490,10,890);
    text(g,"TRANSIENT MODE",{92,505,150,18},13.f);
    text(g,"FINE",{344,505,70,18},13.f);
    text(g,"STEREO",{489,505,70,18},13.f);
    text(g,"BYPASS",{697,505,76,18},13.f);
    text(g,bypass.getToggleState()?"ON":"OFF",{697,577,76,17},11.f,bypass.getToggleState()?amber:cream.withAlpha(.65f));
    text(g,formant.getToggleState()?"ON":"OFF",{127,472,78,15},10.f,formant.getToggleState()?amber:cream.withAlpha(.65f));
#if defined(HALCYON_PRECISION_ENGINE)
    text(g,"PRECISION",{302,53,105,14},10.f,amber.withAlpha(.7f));
#else
    if(engineWarnings>0) text(g,"ENGINE WARNINGS: "+juce::String(engineWarnings),{295,53,178,14},10.f,amber);
#endif
    if(advancedOpen) {
        const juce::Rectangle<float> box(290,75,320,246);
        g.setColour(juce::Colours::black.withAlpha(.65f));g.fillRoundedRectangle(box.translated(0,4),8);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3c3a38),290,75,juce::Colour(0xff1a1a1a),290,321,false));
        g.fillRoundedRectangle(box,8);
        g.setColour(juce::Colour(0xff80756a));g.drawRoundedRectangle(box,8,1);
        text(g,"ADVANCED",{314,88,272,22},14.f);
        text(g,"INPUT",{318,112,90,18},12.f);
        text(g,"OUTPUT",{490,112,90,18},12.f);
    }
}
void HalcyonEditor::timerCallback() {
    inMeter=std::max(processor.takeInputPeak(),inMeter*.85f);
    const float peak=processor.takeOutputPeak();
    outMeter=std::max(peak,outMeter*.85f);
    outputHistory[historyIndex]=peak;historyIndex=(historyIndex+1)%outputHistory.size();
    const auto warnings=processor.getEngineDiagnosticCount();
    if (warnings!=engineWarnings) { engineWarnings=warnings;repaint(295,51,180,16); }
    repaint(137,132,55,133);repaint(328,397,244,70);
    repaint(126,471,80,17);repaint(696,577,78,17);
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
            if (file == juce::File{}) return;
            if (save && !file.hasFileExtension("hspreset")) {
                editor->presetStatus.setText("USE .hspreset", juce::dontSendNotification);
                return;
            }
            const bool ok = save ? editor->processor.savePresetFile(file) : editor->processor.loadPresetFile(file);
            editor->presetStatus.setText(ok ? (save ? "SAVED: " : "LOADED: ")+file.getFileNameWithoutExtension()
                                            : (save ? "SAVE FAILED" : "INVALID PRESET"), juce::dontSendNotification);
        }
    });
}
