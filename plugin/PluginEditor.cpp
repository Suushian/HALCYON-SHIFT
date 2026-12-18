#include "PluginEditor.h"
#include "BinaryData.h"
#include <algorithm>
#include <charconv>
#include <cmath>

namespace {
const auto amber = juce::Colour(0xffffc16b);
const auto cream = juce::Colour(0xffe3d4c3);
constexpr float designScale = 0.85f;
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
void text(juce::Graphics& g, const juce::String& value, juce::Rectangle<int> bounds, juce::Font font, juce::Colour colour=cream) {
    g.setColour(colour); g.setFont(font);
    g.drawText(value, bounds, juce::Justification::centred, true);
}
// Design-space child bounds mapped through its transform into editor pixels.
juce::Rectangle<int> editorBoundsOf(const juce::Component& component) {
    const auto transform = component.getTransform();
    const auto bounds = component.getBounds().toFloat();
    float x1 = bounds.getX(), y1 = bounds.getY();
    float x2 = bounds.getRight(), y2 = bounds.getBottom();
    transform.transformPoint(x1, y1);
    transform.transformPoint(x2, y2);
    return juce::Rectangle<int>(juce::roundToInt(x1), juce::roundToInt(y1),
                                juce::roundToInt(x2 - x1), juce::roundToInt(y2 - y1));
}
}
void AnimatedSlider::synchronise() noexcept {
    hover.reset(0.f);
}
void AnimatedSlider::advanceAnimation(double seconds) noexcept {
    if (hover.advance(isMouseOverOrDragging() || hasKeyboardFocus(true) ? 1.f : 0.f,seconds,.11)) repaint();
}
void AnimatedToggle::synchronise() noexcept { hover.reset(0.f); }
void AnimatedToggle::advanceAnimation(double seconds) noexcept {
    if (hover.advance(isMouseOverOrDragging() || hasKeyboardFocus(true) ? 1.f : 0.f,seconds,.11)) repaint();
}
void AnimatedButton::advanceAnimation(double seconds) noexcept {
    if (hover.advance(isMouseOverOrDragging() || hasKeyboardFocus(true) ? 1.f : 0.f,seconds,.10)) repaint();
}
HalcyonLook::HalcyonLook() {
    regularTypeface=juce::Typeface::createSystemTypefaceFor(BinaryData::IBMPlexSans_Regular_ttf, BinaryData::IBMPlexSans_Regular_ttfSize);
    mediumTypeface=juce::Typeface::createSystemTypefaceFor(BinaryData::IBMPlexSans_Medium_ttf, BinaryData::IBMPlexSans_Medium_ttfSize);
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
juce::Font HalcyonLook::font(float height, bool medium, float tracking) const {
    const auto typeface = medium && mediumTypeface ? mediumTypeface : regularTypeface;
    if (typeface != nullptr)
        return juce::Font(juce::FontOptions(typeface).withHeight(height).withKerningFactor(tracking));
    return juce::Font(juce::FontOptions(height).withKerningFactor(tracking));
}
juce::Font HalcyonLook::getPopupMenuFont() { return font(14.f); }
juce::Font HalcyonLook::getComboBoxFont(juce::ComboBox& box) {
    return font(juce::jlimit(10.f,14.f,float(box.getHeight())*.65f),true);
}
juce::Label* HalcyonLook::createSliderTextBox(juce::Slider& slider) {
    auto* label=juce::LookAndFeel_V4::createSliderTextBox(slider);
    label->setFont(font(12.f,true));
    return label;
}
juce::TextLayout HalcyonLook::tooltipLayout(const juce::String& value,float width) const {
    juce::AttributedString attributed;
    attributed.setJustification(juce::Justification::topLeft);
    attributed.setWordWrap(juce::AttributedString::byWord);
    attributed.setLineSpacing(2.f);
    attributed.append(value,font(12.5f),juce::Colour(0xffeadfce));
    juce::TextLayout layout;
    layout.createLayout(attributed,juce::jmax(1.f,width));
    return layout;
}
juce::Rectangle<int> HalcyonLook::getTooltipBounds(const juce::String& value,juce::Point<int> pos,juce::Rectangle<int> parent) {
    // Same text layout as paint, with room for the title and padding.
    const int contentWidth=juce::GlyphArrangement::getStringWidthInt(font(12.5f),value)+28;
    const int width=juce::jmin(parent.getWidth(),juce::jlimit(176,290,contentWidth));
    if (width<=0 || parent.getHeight()<=0) return {};
    const auto layout=tooltipLayout(value,float(width-28));
    const int height=juce::jmin(parent.getHeight(),juce::roundToInt(std::ceil(layout.getHeight()))+39);
    const int x=pos.x>parent.getCentreX() ? pos.x-width-14 : pos.x+18;
    const int y=pos.y>parent.getCentreY() ? pos.y-height-12 : pos.y+18;
    return juce::Rectangle<int>(x,y,width,height).constrainedWithin(parent);
}
void HalcyonLook::drawTooltip(juce::Graphics& g,const juce::String& value,int width,int height) {
    const auto area=juce::Rectangle<float>(0.f,0.f,float(width),float(height)).reduced(.5f);
    if (area.isEmpty()) return;
    g.setColour(juce::Colour(0xff10100f));g.fillRoundedRectangle(area,6.f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff29251f),0,0,juce::Colour(0xff151513),0,float(height),false));
    g.fillRoundedRectangle(area.reduced(1.f),5.f);
    g.setColour(juce::Colour(0xff8e6b3c));g.drawRoundedRectangle(area,6.f,1.f);
    g.setColour(amber.withAlpha(.82f));g.fillRoundedRectangle(13.f,10.f,3.f,10.f,1.5f);
    g.setColour(juce::Colour(0xffc5a77d));g.setFont(font(9.f,true,.06f));
    g.drawText("CONTROL GUIDE",22,7,juce::jmax(0,width-36),16,juce::Justification::centredLeft,false);
    g.setColour(juce::Colour(0xffb38c58).withAlpha(.24f));g.drawHorizontalLine(26,14.f,float(width-14));
    auto layout=tooltipLayout(value,float(width-28));
    layout.draw(g,{14.f,30.f,float(juce::jmax(1,width-28)),float(juce::jmax(1,height-34))});
}
void HalcyonLook::drawKnob(juce::Graphics& g, juce::Rectangle<float> area, float angle, bool large) const {
    const auto& image=large ? largeKnob : smallKnob;
    if (!image.isValid()) return;
    juce::Graphics::ScopedSaveState state(g);
    g.addTransform(juce::AffineTransform::rotation(angle,area.getCentreX(),area.getCentreY()));
    // Graphics::drawImage uses the current colour's alpha. Hover/tick paint
    // can leave a translucent brush, which otherwise fades the whole knob.
    g.setColour(juce::Colours::white);
    g.drawImage(image,area,juce::RectanglePlacement::stretchToFit);
}
void HalcyonLook::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                   float position, float start, float end, juce::Slider& slider) {
    const auto id=slider.getComponentID();
    const bool main=id=="pitch";
    const bool onPanel=id=="pitch" || id=="mix" || id=="character";
    const float size=juce::jmax(0.0f,float(juce::jmin(w,h))*(main ? .845f : onPanel ? .86f : .80f));
    const float cx=float(x)+w*.5f, cy=float(y)+h*.5f;
    // The scales are real UI, not printed behind the moving control. A
    // single stationary scale prevents reference-art indicators reappearing.
    const float radius=size*.5f;
    const int ticks=main ? 32 : 16;
    for(int i=0;i<=ticks;++i) {
        const float angle=start+(end-start)*float(i)/float(ticks);
        g.setColour(cream.withAlpha(i%4==0?.65f:.32f));
        g.drawLine(cx+std::sin(angle)*(radius+3),cy-std::cos(angle)*(radius+3),
                   cx+std::sin(angle)*(radius+7),cy-std::cos(angle)*(radius+7),1.f);
    }
    if (const auto* animated=dynamic_cast<const AnimatedSlider*>(&slider)) {
        if (animated->hoverAmount()>0.f) {
            g.setColour(amber.withAlpha(.24f*animated->hoverAmount()));
            g.drawEllipse(cx-size*.5f-1.f,cy-size*.5f-1.f,size+2.f,size+2.f,1.5f);
        }
    }
    drawKnob(g,{cx-size*.5f,cy-size*.5f,size,size},start+position*(end-start),main);
}
void HalcyonLook::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) {
    auto r=b.getLocalBounds().toFloat().reduced(.5f);
    const auto* animated=dynamic_cast<const AnimatedButton*>(&b);
    const float glow=animated ? animated->hoverAmount() : (over ? 1.f : 0.f);
    g.setColour(down ? juce::Colour(0xff37302a) : juce::Colour(0xff191919).interpolatedWith(juce::Colour(0xff35312c),glow));
    g.fillRoundedRectangle(r,4.f);
    g.setColour(juce::Colour(0xff71675d).interpolatedWith(amber.withAlpha(.9f),glow*.45f));g.drawRoundedRectangle(r,4.f,1.f);
}
void HalcyonLook::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) {
    text(g,b.getButtonText(),b.getLocalBounds(),font(10.5f,true,.035f),cream);
}
void HalcyonLook::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool) {
    const bool enabled=b.getToggleState();
    const auto* animated=dynamic_cast<const AnimatedToggle*>(&b);
    const float state=animated ? animated->visualState() : (enabled ? 1.f : 0.f);
    const float hover=animated ? animated->hoverAmount() : (over ? 1.f : 0.f);
    if(b.getComponentID()=="formant") {
        auto r=b.getLocalBounds().toFloat().reduced(3.f);
        const float side=juce::jmin(r.getWidth(),r.getHeight())-6.f;
        if (hover>0.f) { g.setColour(amber.withAlpha(.22f*hover));g.drawEllipse(r,1.5f); }
        for (float angle : {-.75f,.75f}) {
            const float radius=side*.5f;
            g.setColour(cream.withAlpha(.6f));
            g.drawLine(r.getCentreX()+std::sin(angle)*(radius+2),r.getCentreY()-std::cos(angle)*(radius+2),
                       r.getCentreX()+std::sin(angle)*(radius+5),r.getCentreY()-std::cos(angle)*(radius+5),1.f);
        }
        drawKnob(g,{r.getCentreX()-side*.5f,r.getCentreY()-side*.5f,side,side},-.75f+1.5f*state,false);
        return;
    }
    auto r=b.getLocalBounds().toFloat().reduced(2.f);
    if (b.getComponentID()=="stereo_link") {
        auto pill=r.removeFromLeft(51).withSizeKeepingCentre(49,24);
        g.setColour(juce::Colour(0xff0b0b0b));g.fillRoundedRectangle(pill,12);
        g.setColour(juce::Colour(0xff69615a));g.drawRoundedRectangle(pill,12,1);
        const float cx=pill.getX()+12+state*(pill.getWidth()-24);
        g.setColour(juce::Colour(0xff6e6a65).interpolatedWith(amber,state));g.fillEllipse(cx-7,pill.getCentreY()-7,14,14);
        g.setColour(cream);g.setFont(font(12.f,true));
        g.drawText(enabled?"STEREO LINK  ON":"STEREO LINK  OFF",r.toNearestInt(),juce::Justification::centredLeft,true);
        return;
    }
    // A literal bypass switch: illuminated right = bypass on.
    g.setColour(juce::Colour(0xff101010));g.fillRoundedRectangle(r, r.getHeight()*.5f);
    g.setColour(juce::Colour(0xff716b65));g.drawRoundedRectangle(r,r.getHeight()*.5f,1.2f);
    const float cx=r.getX()+r.getHeight()*.5f+state*(r.getWidth()-r.getHeight());
    const float cy=r.getCentreY(), radius=r.getHeight()*.30f;
    if(state>0.f){g.setColour(amber.withAlpha(.2f*state));g.fillEllipse(cx-radius*1.65f,cy-radius*1.65f,radius*3.3f,radius*3.3f);}
    const auto off=juce::Colour(0xff79716a).interpolatedWith(juce::Colour(0xffb4aaa0),hover);
    g.setColour(off.interpolatedWith(amber,state));
    g.fillEllipse(cx-radius,cy-radius,radius*2,radius*2);
}

WaveformDisplay::WaveformDisplay(const halcyon::ui::WaveformHistory& history)
    : source(history), sequence(history.currentSequence()) {
    setComponentID("waveform");
    setTitle("Live output waveform");
    setInterceptsMouseClicks(false, false);
    startTimerHz(30);
}
void WaveformDisplay::timerCallback() {
    if (isShowing()) refresh(juce::Time::getMillisecondCounterHiRes());
}
void WaveformDisplay::refresh(double nowMs) {
    halcyon::ui::WaveformHistory::Snapshot next{};
    bool discontinuity=false;
    const auto current=source.read(next,&discontinuity);
    if (current!=sequence) {
        if (discontinuity) {
            sequence=current;cutoffSequence=current;points.fill({});live=false;repaint();return;
        }
        sequence=current; points=next; lastDataMs=nowMs; live=true;
        // Do not join old audio across a host stop/suspended callback gap.
        if (cutoffSequence!=0) {
            const auto fresh=std::min<std::uint64_t>(current-cutoffSequence,points.size());
            std::fill(points.begin(),points.end()-static_cast<std::ptrdiff_t>(fresh),halcyon::ui::WaveformHistory::Point{});
            if (fresh==points.size()) cutoffSequence=0;
        }
        repaint();
    } else if (live && nowMs-lastDataMs>800.0) {
        cutoffSequence=sequence;points.fill({});live=false;repaint();
    }
}
void WaveformDisplay::paint(juce::Graphics& g) {
    const auto bounds=getLocalBounds().toFloat().reduced(.5f);
    g.setColour(juce::Colour(0xff080909));g.fillRoundedRectangle(bounds,4.f);
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff191713),0,0,
                                          juce::Colour(0xff0b0b0a),0,bounds.getBottom(),false));
    g.fillRoundedRectangle(bounds.reduced(1.f),3.f);
    g.setColour(juce::Colour(0xff69553a));g.drawRoundedRectangle(bounds,4.f,1.f);
    g.setColour(juce::Colour(0xff9f896b).withAlpha(.28f));
    g.drawHorizontalLine(2,7.f,bounds.getRight()-7.f);
    const auto graph=juce::Rectangle<float>(9.f,20.f,float(getWidth())-18.f,float(getHeight())-27.f);
    {
        juce::Graphics::ScopedSaveState clip(g);
        g.reduceClipRegion(graph.toNearestInt());
        g.setColour(juce::Colour(0xffb8935f).withAlpha(.07f));
        for (int i=0;i<=8;++i) {
            const float x=graph.getX()+graph.getWidth()*float(i)/8.f;
            g.drawVerticalLine(juce::roundToInt(x),graph.getY(),graph.getBottom());
        }
        for (int i=0;i<=4;++i) {
            const float y=graph.getY()+graph.getHeight()*float(i)/4.f;
            g.drawHorizontalLine(juce::roundToInt(y),graph.getX(),graph.getRight());
        }
        const float mid=graph.getCentreY(), range=graph.getHeight()*.46f;
        g.setColour(juce::Colour(0xffd5a56c).withAlpha(.16f));
        g.drawHorizontalLine(juce::roundToInt(mid),graph.getX(),graph.getRight());
        juce::Path glow, waveformPath;
        for (std::size_t i=0;i<points.size();++i) {
            const float x=graph.getX()+graph.getWidth()*float(i)/float(points.size()-1);
            const float top=mid-points[i].maximum*range, bottom=mid-points[i].minimum*range;
            if (bottom-top<.25f) continue;
            glow.startNewSubPath(x,top);glow.lineTo(x,bottom);
            waveformPath.startNewSubPath(x,top);waveformPath.lineTo(x,bottom);
        }
        g.setColour(juce::Colour(0xffffb657).withAlpha(.18f));
        g.strokePath(glow,juce::PathStrokeType(3.f));
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffdf9b),0,graph.getY(),
                                              juce::Colour(0xffd99642),0,graph.getBottom(),false));
        g.strokePath(waveformPath,juce::PathStrokeType(.85f));
        if (live) {
            g.setColour(juce::Colour(0xffffcf82).withAlpha(.50f));
            g.drawVerticalLine(juce::roundToInt(graph.getRight()-1),graph.getY(),graph.getBottom());
        }
    }
    const auto* customLook=dynamic_cast<const HalcyonLook*>(&getLookAndFeel());
    const auto waveFont=[&](float size,bool medium,float tracking) {
        return customLook ? customLook->font(size,medium,tracking) : juce::Font(juce::FontOptions(size));
    };
    g.setFont(waveFont(8.f,true,.04f));
    g.setColour(juce::Colour(0xffd3bd9e).withAlpha(.8f));
    g.drawText("OUTPUT  /  WAVEFORM",10,6,130,11,juce::Justification::centredLeft,false);
    g.setColour(live ? juce::Colour(0xffffc875) : juce::Colour(0xff756f65));
    g.fillEllipse(float(getWidth())-51.f,9.f,4.f,4.f);
    g.setFont(waveFont(8.f,true,.02f));
    g.drawText(live ? "LIVE" : "IDLE",getWidth()-44,6,34,11,juce::Justification::centredLeft,false);
}

HalcyonEditor::HalcyonEditor(HalcyonProcessor& p) : AudioProcessorEditor(p), processor(p), waveform(p.getWaveformHistory()) {
    addAndMakeVisible(waveform);
    addAndMakeVisible(pitchDisplay);
    panel=juce::ImageCache::getFromMemory(BinaryData::reference_panel_jpg,BinaryData::reference_panel_jpgSize);
    setLookAndFeel(&look);
    addChildComponent(menu);
    tooltips.setOpaque(false);
    pitch.setComponentID("pitch"); mix.setComponentID("mix"); character.setComponentID("character");
    fine.setComponentID("fine"); input.setComponentID("input"); output.setComponentID("output"); stereo.setComponentID("stereo_width");
    formant.setComponentID("formant"); bypass.setComponentID("bypass"); stereoLink.setComponentID("stereo_link");
    mode.setComponentID("mode"); advanced.setComponentID("advanced"); pitchValue.setComponentID("pitch_value");
    mode.onShowPopup=[this]{showModeMenu();};
    loadPreset.setComponentID("preset_load");savePreset.setComponentID("preset_save");
    setupKnob(pitch,0," st","Pitch in semitones. Double-click to reset; edit the numeric display below.",false);
    setupKnob(fine,0," ct","Fine adjustment in cents.",true);
    setupKnob(mix,100," %","Dry/wet mix, latency aligned. Double-click to reset.",false);
    setupKnob(character,25," %","Wet saturation; higher values add harmonics and can raise level.",false);
    setupKnob(input,0," dB","Input gain before the pitch engine.",true);
    setupKnob(output,0," dB","Output gain after the mix.",true);
    setupKnob(stereo,100," %","Stereo width: 0% mono, 100% unchanged, 200% wider.",true);
    for(auto* s:{&pitch,&fine,&mix,&character,&input,&output,&stereo}) {
        addAndMakeVisible(*s);
        // Text boxes were created before parenting, when the host's default
        // look-and-feel was in effect. Recreate them with our embedded font.
        s->lookAndFeelChanged();
    }
    formant.setTooltip("Formant preservation is a two-state switch. Click to toggle.");
    formant.setTitle("Preserve formants");
    bypass.setTooltip("Bypass ON passes latency-aligned untrimmed input.");
    bypass.setTitle("Bypass");
    stereoLink.setTooltip("Linked uses stereo coherence; OFF processes channels apart. No effect for mono.");
    stereoLink.setTitle("Stereo Link");
    for(auto* b:{&formant,&bypass,&stereoLink}) { b->setClickingTogglesState(true);addAndMakeVisible(*b); }
    mode.addItem("NEUTRAL",1);mode.addItem("SOFT",2);mode.addItem("PUNCH",3);
    mode.setTooltip("Wet transient shaping after pitch, not separate pitch algorithms.");addAndMakeVisible(mode);
    loadPreset.setTooltip("Load a HALCYON preset.");savePreset.setTooltip("Save a HALCYON preset.");
    loadPreset.onClick=[this]{showPresetMenu();};savePreset.onClick=[this]{choosePreset(true);};
    advanced.setTooltip("Show input, output and Stereo Link controls.");
    advanced.onClick=[this]{setAdvanced(!advancedOpen);};
    addAndMakeVisible(loadPreset);addAndMakeVisible(savePreset);addAndMakeVisible(advanced);
    creatorCredit.setComponentID("creator_credit");
    creatorCredit.setTitle("Created by SUSHIAN");
    creatorCredit.setText("BY SUSHIAN",juce::dontSendNotification);
    creatorCredit.setColour(juce::Label::textColourId,cream.withAlpha(.78f));
    creatorCredit.setFont(look.font(11.f,true,.09f));
    creatorCredit.setJustificationType(juce::Justification::centredLeft);
    creatorCredit.setInterceptsMouseClicks(false,false);
    addAndMakeVisible(creatorCredit);
    presetStatus.setColour(juce::Label::textColourId,cream.withAlpha(.8f));
    presetStatus.setFont(look.font(10.f,false,.015f));presetStatus.setJustificationType(juce::Justification::centredRight);
    presetStatus.setText("USER PRESETS",juce::dontSendNotification);addAndMakeVisible(presetStatus);
    pitchValue.setColour(juce::Label::textColourId,amber);
    pitchValue.setColour(juce::Label::backgroundColourId,juce::Colour(0xff100e0b));
    pitchValue.setColour(juce::Label::outlineColourId,juce::Colour(0xff51402e));
    pitchValue.setColour(juce::Label::textWhenEditingColourId,amber);
    pitchValue.setColour(juce::Label::backgroundWhenEditingColourId,juce::Colour(0xff100e0b));
    pitchValue.setFont(look.font(25.f,true));pitchValue.setJustificationType(juce::Justification::centred);
    pitchValue.setEditable(true,true,false);pitchValue.setTooltip("Click and type a semitone value from -12 to +12.");
    pitchValue.onTextChange=[this] {
        auto v=pitchValue.getText().trim();
        if (v.endsWithIgnoreCase("st")) v=v.dropLastCharacters(2).trim();
        const auto str=v.toStdString();
        const char* first=str.data();const char* last=first+str.size();
        if(first!=last && *first=='+') {
            ++first;
            if(first!=last && (*first=='+' || *first=='-')) first=last;
        }
        int parsed=0;
        const auto result=std::from_chars(first,last,parsed);
        if(first!=last && result.ec==std::errc{} && result.ptr==last)
            pitch.setValue(juce::jlimit(-12,12,parsed),juce::sendNotificationSync);
        updatePitchText();
    };
    addAndMakeVisible(pitchValue);
    pitch.onValueChange=[this]{updatePitchText();};
    mix.onValueChange=[this]{repaintDesign(700,287,68,16);};
    character.onValueChange=[this]{repaintDesign(700,470,68,16);};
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
    for(auto* slider:{&pitch,&fine,&mix,&character,&input,&output,&stereo}) slider->synchronise();
    for(auto* toggle:{&formant,&bypass,&stereoLink}) toggle->synchronise();
    updatePitchText();setAdvanced(false);setSize(765,544);
    lastFrameMs=juce::Time::getMillisecondCounterHiRes();startTimerHz(60);
    processor.waveformViewerOpened();
}
HalcyonEditor::~HalcyonEditor() { stopTimer();processor.waveformViewerClosed();setLookAndFeel(nullptr); }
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
void HalcyonEditor::showModeMenu() {
    const int current = mode.getSelectedId();
    const char* names[] = {"NEUTRAL", "SOFT", "PUNCH"};
    std::vector<HalcyonMenu::Item> items;
    for (int i = 0; i < 3; ++i)
        items.push_back({names[i], current == i + 1, false, [this, i] {
            mode.setSelectedId(i + 1, juce::sendNotificationSync);
        }});
    menu.show("TRANSIENT MODE", std::move(items), editorBoundsOf(mode), 176, *this);
}
void HalcyonEditor::showPresetMenu() {
    std::vector<HalcyonMenu::Item> items;
    auto files = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                     .findChildFiles(juce::File::findFiles, false, "*.hspreset");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) {
        return a.getFileName().compareIgnoreCase(b.getFileName()) < 0;
    });
    int shown = 0;
    for (const auto& file : files) {
        if (shown++ >= 8) break;
        items.push_back({file.getFileNameWithoutExtension(), false, false, [this, file] {
            const bool ok = processor.loadPresetFile(file);
            presetStatus.setText(ok ? "LOADED: " + file.getFileNameWithoutExtension() : "INVALID PRESET",
                                 juce::dontSendNotification);
        }});
    }
    if (!items.empty()) items.push_back({"", false, true, {}});
    items.push_back({"BROWSE...", false, false, [this] { choosePreset(false); }});
    menu.show("LOAD PRESET", std::move(items), editorBoundsOf(loadPreset), 224, *this);
}
void HalcyonEditor::rebuildScaledPanel() {
    if (!panel.isValid() || getWidth() <= 0 || getHeight() <= 0) { scaledPanel = {}; return; }
    const float scale = juce::jmax(1.0f, getDesktopScaleFactor());
    const int width = juce::jmax(1, juce::roundToInt(float(getWidth()) * scale));
    const int height = juce::jmax(1, juce::roundToInt(float(getHeight()) * scale));
    if (scaledPanel.isValid() && scaledPanel.getWidth() == width
        && scaledPanel.getHeight() == height && scaledPanelScale == scale) return;
    juce::Image next(juce::Image::ARGB, width, height, true);
    {
        juce::Graphics g(next);
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(panel, next.getBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    }
    scaledPanel = std::move(next);
    scaledPanelScale = scale;
}
void HalcyonEditor::resized() {
    pitch.setBounds(335,107,230,230);pitchValue.setBounds(397,329,106,41);
    mix.setBounds(679,150,110,110);character.setBounds(679,334,110,110);
    formant.setBounds(119,342,94,94);
    mode.setBounds(94,540,145,28);
    fine.setBounds(344,524,70,78);stereo.setBounds(489,524,70,78);
    bypass.setBounds(696,535,78,39);
    waveform.setBounds(329,398,242,68);
    pitchDisplay.setBounds(329,468,242,20);
    input.setBounds(318,131,90,105);output.setBounds(490,131,90,105);
    stereoLink.setBounds(333,264,235,32);
    creatorCredit.setBounds(166,59,130,16);
    presetStatus.setBounds(337,23,182,24);
    loadPreset.setBounds(537,23,61,25);savePreset.setBounds(604,23,61,25);advanced.setBounds(671,23,94,25);
    // Transform in parent coordinates so paint and hit-testing share the same
    // design-space geometry, while retaining readable 85% sizing.
    const std::array<juce::Component*,19> controls{{&pitch, &pitchValue, &mix, &character,
                            &formant, &mode, &fine, &stereo, &bypass, &input, &output,
                            &stereoLink, &presetStatus, &loadPreset, &savePreset, &advanced, &waveform,
                            &pitchDisplay, &creatorCredit}};
    for (auto* component : controls)
        component->setTransform(juce::AffineTransform::scale(designScale));
    rebuildScaledPanel();
}
void HalcyonEditor::drawMeter(juce::Graphics& g,int x,int y,float level) {
    g.setColour(juce::Colour(0xff12100d));g.fillRoundedRectangle(float(x),float(y),16.f,132.f,3.f);
    g.setColour(juce::Colour(0xff55483a));g.drawRoundedRectangle(float(x),float(y),16.f,132.f,3.f,1.f);
    const float db=juce::Decibels::gainToDecibels(level,-60.f);
    const float lit=juce::jlimit(0.f,12.f,(db+60.f)/60.f*12.f);
    for(int i=0;i<12;++i) {
        const float amount=juce::jlimit(0.f,1.f,lit-float(i));
        g.setColour(juce::Colour(0xff493727).interpolatedWith(amber,amount));
        g.fillRoundedRectangle(float(x+3),float(y+121-i*10),10.f,7.f,1.4f);
    }
}
void HalcyonEditor::repaintDesign(int x, int y, int width, int height) {
    repaint(juce::Rectangle<float>(float(x),float(y),float(width),float(height))
                .transformedBy(juce::AffineTransform::scale(designScale)).getSmallestIntegerContainer());
}
void HalcyonEditor::paint(juce::Graphics& g) {
    g.fillAll(black);
    rebuildScaledPanel();
    if (scaledPanel.isValid())
        g.drawImageTransformed(scaledPanel, juce::AffineTransform::scale(scaledPanelScale > 0.0f ? 1.0f / scaledPanelScale : 1.0f));
    else if (panel.isValid())
        g.drawImage(panel,getLocalBounds().toFloat(),juce::RectanglePlacement::stretchToFit);
    g.addTransform(juce::AffineTransform::scale(designScale));
    // The embedded panel has its decorative header controls removed with a
    // feathered reconstruction; real buttons sit directly on its texture.
    drawMeter(g,138,132,inMeter);drawMeter(g,173,132,outMeter);
    g.setColour(cream);g.setFont(look.font(25.f,true,.075f));
    g.drawText("HALCYON SHIFT",55,28,265,29,juce::Justification::centredLeft,false);
    g.setColour(amber.withAlpha(.78f));g.setFont(look.font(11.f,true,.11f));
    g.drawText("PITCH SHIFTER",56,59,100,16,juce::Justification::centredLeft,false);
    g.setColour(amber.withAlpha(.35f));g.drawVerticalLine(160,62.f,72.f);
    text(g,"PITCH",{412,78,76,20},look.font(15.f,true,.065f));
    text(g,"IN",{132,109,28,16},look.font(11.f,true,.035f));
    text(g,"OUT",{168,109,30,16},look.font(11.f,true,.035f));
    text(g,"MIX",{698,268,72,20},look.font(14.f,true,.045f));
    text(g,"FORMANT",{117,452,98,20},look.font(14.f,true,.04f));
    text(g,"CHARACTER",{676,452,116,20},look.font(14.f,true,.04f));
    text(g,juce::String(mix.getValue(),1)+"%",{700,287,68,14},look.font(10.f,true),amber.withAlpha(.8f));
    text(g,juce::String(character.getValue(),1)+"%",{700,470,68,14},look.font(10.f,true),amber.withAlpha(.8f));
    // The reference's bottom controls are decorative. Rebuild this plate with
    // the real parameter names and states instead of suggesting fake modes.
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff252525),0,491,juce::Colour(0xff111111),0,629,false));
    g.fillRect(10,490,880,135);
    g.setColour(juce::Colour(0xff62605c));g.drawHorizontalLine(490,10,890);
    text(g,"TRANSIENT MODE",{92,505,150,18},look.font(13.f,true,.035f));
    text(g,"FINE",{344,505,70,18},look.font(13.f,true,.035f));
    text(g,"STEREO",{489,505,70,18},look.font(13.f,true,.035f));
    text(g,"BYPASS",{697,505,76,18},look.font(13.f,true,.035f));
    text(g,bypass.getToggleState()?"ON":"OFF",{697,577,76,17},look.font(11.f,true,.035f),bypass.getToggleState()?amber:cream.withAlpha(.65f));
    text(g,formant.getToggleState()?"ON":"OFF",{127,472,78,15},look.font(10.f,true,.035f),formant.getToggleState()?amber:cream.withAlpha(.65f));
    if (!processor.isAudioConfigurationSupported())
        text(g,"UNSUPPORTED AUDIO CONFIGURATION",{270,53,230,14},look.font(9.f,true),amber);
    else if(engineWarnings>0) text(g,"ENGINE WARNINGS: "+juce::String(engineWarnings),{295,53,178,14},look.font(10.f,true),amber);
    if(advancedOpen) {
        juce::Graphics::ScopedSaveState fadeState(g);
        const juce::Rectangle<float> box(290,75,320,246);
        g.setColour(juce::Colours::black.withAlpha(.65f));g.fillRoundedRectangle(box.translated(0,4),8);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3c3a38),290,75,juce::Colour(0xff1a1a1a),290,321,false));
        g.fillRoundedRectangle(box,8);
        g.setColour(juce::Colour(0xff80756a));g.drawRoundedRectangle(box,8,1);
        text(g,"ADVANCED",{314,88,272,22},look.font(14.f,true,.05f));
        text(g,"INPUT",{318,112,90,18},look.font(12.f,true,.04f));
        text(g,"OUTPUT",{490,112,90,18},look.font(12.f,true,.04f));
    }
}
void HalcyonEditor::timerCallback() {
    const double now=juce::Time::getMillisecondCounterHiRes();
    // Timers are scheduled by the host UI thread; use elapsed time so a late
    // frame does not change the perceived animation or meter decay speed.
    const double seconds=juce::jlimit(0.0,.25,(now-lastFrameMs)*.001);
    lastFrameMs=now;
    // Hosts may keep an editor instance alive while its window is hidden.
    if (!isShowing()) return;
    for(auto* slider:{&pitch,&fine,&mix,&character,&input,&output,&stereo}) slider->advanceAnimation(seconds);
    for(auto* toggle:{&formant,&bypass,&stereoLink}) toggle->advanceAnimation(seconds);
    for(auto* button:{&loadPreset,&savePreset,&advanced}) button->advanceAnimation(seconds);
    const float decay=float(std::exp(-seconds/.205));
    const float oldIn=inMeter, oldOut=outMeter;
    inMeter=std::max(processor.takeInputPeak(),inMeter*decay);
    const float peak=processor.takeOutputPeak();
    outMeter=std::max(peak,outMeter*decay);
    if(inMeter<1.e-6f) inMeter=0;
    if(outMeter<1.e-6f) outMeter=0;
    const bool configurationSupported=processor.isAudioConfigurationSupported();
    if (lastConfigurationSupported!=configurationSupported) {
        lastConfigurationSupported=configurationSupported;repaintDesign(270,51,230,16);
    }
    const auto warnings=processor.getEngineDiagnosticCount();
    if (warnings!=engineWarnings) { engineWarnings=warnings;repaintDesign(295,51,180,16); }
    if (oldIn!=inMeter || oldOut!=outMeter) repaintDesign(137,132,55,133);
    const bool formantState=formant.getToggleState(), bypassState=bypass.getToggleState();
    if (formantState!=lastFormantState) { lastFormantState=formantState; repaintDesign(126,471,80,17); }
    if (bypassState!=lastBypassState) { lastBypassState=bypassState; repaintDesign(696,577,78,17); }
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
