#include "PluginProcessor.h"
#include "PluginEditor.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <algorithm>
#include <vector>
#include <limits>

static bool near(float a, float b) { return std::abs(a-b) < 0.0001f; }
static juce::RangedAudioParameter& param(HalcyonProcessor& p, const char* id) {
    for (auto* candidate : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(candidate))
            if (r->getParameterID() == id) return *r;
    assert(false); std::abort();
}
static void set(HalcyonProcessor& p, const char* id, float value) {
    auto& r=param(p,id); r.setValueNotifyingHost(r.convertTo0to1(value));
}
int main() {
    juce::ScopedJuceInitialiser_GUI gui;
    HalcyonProcessor p;
    p.setPlayConfigDetails(2,2,48000,128);
    set(p,"mix",0); set(p,"character",0);
    p.prepareToPlay(48000,128);
    assert(p.getLatencySamples()>0);
    juce::MidiBuffer midi;
    // Dry output, variable block sizes including larger than prepared size.
    const int total=p.getLatencySamples()+2000;
    std::vector<float> result; result.reserve(total);
    for(int pos=0;pos<total;) {
        const int n=std::min(pos==0?1:777,total-pos);
        juce::AudioBuffer<float> b(2,n); b.clear();
        if(pos==0){b.setSample(0,0,0.5f);b.setSample(1,0,0.5f);}
        p.processBlock(b,midi);
        for(int i=0;i<n;++i){assert(near(b.getSample(0,i),b.getSample(1,i)));result.push_back(b.getSample(0,i));}
        pos+=n;
    }
    for(int i=0;i<total;++i) assert(near(result[i],i==p.getLatencySamples()?0.5f:0));
    // Project state must restore newly added parameters.
    set(p,"pitch",3); set(p,"fine",37); set(p,"formant",1);
    juce::MemoryBlock state; p.getStateInformation(state); assert(state.getSize()>0);
    HalcyonProcessor restored; restored.setStateInformation(state.getData(),int(state.getSize()));
    assert(near(param(restored,"pitch").getValue(),param(p,"pitch").getValue()));
    assert(near(param(restored,"fine").getValue(),param(p,"fine").getValue()));
    assert(near(param(restored,"formant").getValue(),param(p,"formant").getValue()));
    // Presets round-trip all parameter values, reject bad content without
    // partially applying state, and leave project-state serialization intact.
    set(p,"input",-6); set(p,"output",4); set(p,"mix",42); set(p,"character",17); set(p,"bypass",1); set(p,"mode",2); set(p,"stereo_link",0);
    const juce::File preset = juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getNonexistentChildFile("halcyon-preset-test", ".hspreset", false);
    assert(p.savePresetFile(preset));
    juce::MemoryBlock presetData;
    assert(preset.loadFileAsData(presetData));
    std::vector<float> expected;
    for (auto* parameter : p.getParameters()) expected.push_back(parameter->getValue());
    for (auto* parameter : p.getParameters()) parameter->setValueNotifyingHost(parameter->getDefaultValue());
    assert(p.loadPresetFile(preset));
    for (int i=0; i<p.getParameters().size(); ++i) assert(near(expected[static_cast<size_t>(i)],p.getParameters()[i]->getValue()));
    auto tree = p.getParametersState().copyState();
    tree.setProperty("schemaVersion",4,nullptr);
    auto checkRejected = [&](const juce::ValueTree& invalid) {
        auto xml=invalid.createXml(); assert(xml != nullptr);
        juce::MemoryBlock data; juce::AudioProcessor::copyXmlToBinary(*xml,data);
        assert(!p.applyPresetData(data.getData(),int(data.getSize())));
        for (int i=0; i<p.getParameters().size(); ++i) assert(near(expected[static_cast<size_t>(i)],p.getParameters()[i]->getValue()));
        p.setStateInformation(data.getData(),int(data.getSize()));
        for (int i=0; i<p.getParameters().size(); ++i) assert(near(expected[static_cast<size_t>(i)],p.getParameters()[i]->getValue()));
    };
    { auto bad=tree.createCopy(); bad.setProperty("schemaVersion",999,nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.removeChild(0,nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.getChild(1).setProperty("id",bad.getChild(0).getProperty("id"),nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.getChild(0).setProperty("value","invalid",nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.getChild(0).setProperty("value",1000000,nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.getChild(0).setProperty("value","nan",nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); for (auto child : bad) if (child.getProperty("id").toString()=="mode") child.setProperty("value",0.5,nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); for (auto child : bad) if (child.getProperty("id").toString()=="stereo_link") child.setProperty("value",0.5,nullptr); checkRejected(bad); }
    // Version 1 presets and project states predate stereo width and must
    // restore its neutral default, not whatever the current instance uses.
    auto legacy=tree.createCopy();
    for (int i=legacy.getNumChildren()-1;i>=0;--i)
        if (legacy.getChild(i).getProperty("id").toString()=="stereo_width" || legacy.getChild(i).getProperty("id").toString()=="mode" || legacy.getChild(i).getProperty("id").toString()=="stereo_link") legacy.removeChild(i,nullptr);
    legacy.setProperty("schemaVersion",1,nullptr);
    juce::MemoryBlock legacyData;
    auto legacyXml=legacy.createXml(); assert(legacyXml != nullptr);
    juce::AudioProcessor::copyXmlToBinary(*legacyXml,legacyData);
    set(p,"stereo_width",0);
    assert(p.applyPresetData(legacyData.getData(),int(legacyData.getSize())));
    assert(near(param(p,"stereo_width").getValue(),0.5f));
    assert(near(param(p,"mode").getValue(),0.0f));
    assert(near(param(p,"stereo_link").getValue(),1.0f));
    set(p,"stereo_width",0); set(p,"mode",2); set(p,"stereo_link",0);
    p.setStateInformation(legacyData.getData(),int(legacyData.getSize()));
    assert(near(param(p,"stereo_width").getValue(),0.5f));
    assert(near(param(p,"mode").getValue(),0.0f));
    assert(near(param(p,"stereo_link").getValue(),1.0f));
    auto v2=tree.createCopy();
    for(int i=v2.getNumChildren()-1;i>=0;--i)
        if(v2.getChild(i).getProperty("id").toString()=="mode" || v2.getChild(i).getProperty("id").toString()=="stereo_link") v2.removeChild(i,nullptr);
    v2.setProperty("schemaVersion",2,nullptr);
    juce::MemoryBlock v2data; auto v2xml=v2.createXml(); assert(v2xml != nullptr);
    juce::AudioProcessor::copyXmlToBinary(*v2xml,v2data);
    set(p,"mode",2); assert(p.applyPresetData(v2data.getData(),int(v2data.getSize())));
    assert(near(param(p,"mode").getValue(),0.0f));
    set(p,"mode",2); p.setStateInformation(v2data.getData(),int(v2data.getSize()));
    assert(near(param(p,"mode").getValue(),0.0f));
    assert(near(param(p,"stereo_link").getValue(),1.0f));
    auto v3=tree.createCopy();
    for(int i=v3.getNumChildren()-1;i>=0;--i)
        if(v3.getChild(i).getProperty("id").toString()=="stereo_link") v3.removeChild(i,nullptr);
    v3.setProperty("schemaVersion",3,nullptr);
    juce::MemoryBlock v3data; auto v3xml=v3.createXml(); assert(v3xml != nullptr);
    juce::AudioProcessor::copyXmlToBinary(*v3xml,v3data);
    set(p,"stereo_link",0); assert(p.applyPresetData(v3data.getData(),int(v3data.getSize())));
    assert(near(param(p,"stereo_link").getValue(),1.0f));
    assert(near(param(p,"mode").getValue(),1.0f)); // stored mode 2, normalized
    set(p,"stereo_link",0); p.setStateInformation(v3data.getData(),int(v3data.getSize()));
    assert(near(param(p,"stereo_link").getValue(),1.0f));
    assert(!p.applyPresetData(nullptr,0));
    p.setStateInformation(nullptr,0);
    assert(!p.loadPresetFile(preset.getSiblingFile("does-not-exist.hspreset")));
    assert(preset.deleteFile());
    // Bypass is raw input with same delay, independent of gains.
    set(p,"input",24); set(p,"output",24); set(p,"bypass",1);
    p.prepareToPlay(48000,128);
    result.clear();
    for(int pos=0;pos<total;) {
        const int n=std::min(257,total-pos); juce::AudioBuffer<float> b(2,n);b.clear();
        if(pos==0){b.setSample(0,0,0.5f);b.setSample(1,0,0.5f);}
        p.processBlock(b,midi);
        for(int i=0;i<n;++i) result.push_back(b.getSample(0,i));
        pos+=n;
    }
    for(int i=0;i<total;++i) assert(near(result[i],i==p.getLatencySamples()?0.5f:0));
    // Steady sine in fully wet +3 st (neutral character), after warm-up.
    set(p,"input",0);set(p,"output",0);set(p,"bypass",0);set(p,"pitch",3);set(p,"fine",0);set(p,"mix",100);set(p,"formant",0);
    p.prepareToPlay(48000,128);
    result.clear();
    constexpr int length=48000*3;
    for(int pos=0;pos<length;) {
        const int n=std::min(128,length-pos);juce::AudioBuffer<float>b(2,n);
        for(int i=0;i<n;++i){float x=float(0.2*std::sin(2*3.141592653589793*220*(pos+i)/48000));b.setSample(0,i,x);b.setSample(1,i,x);}
        p.processBlock(b,midi);
        for(int i=0;i<n;++i)result.push_back(b.getSample(0,i));
        pos+=n;
    }
    int first=-1,last=-1,crossings=0;
    for(int i=96001;i<length;++i)if(result[i-1]<0&&result[i]>=0){if(first<0)first=i;last=i;++crossings;}
    assert(crossings>100);
    const double hz=double(crossings-1)*48000/double(last-first);
    assert(std::abs(1200*std::log2(hz/(220*std::pow(2.0,3.0/12))))<5.0);
    // At zero pitch, wet with neutral effects is exactly latency-aligned dry.
    set(p,"pitch",0);set(p,"fine",0);set(p,"formant",0);set(p,"character",0);set(p,"mode",0);set(p,"stereo_width",100);
    p.prepareToPlay(48000,128);
    { const int delay=p.getLatencySamples(), length=delay+8192;
      std::vector<float> input(length), output(length);
      for(int i=0;i<length;++i)input[i]=float(.16*std::sin(i*.037)+.07*std::sin(i*.113));
      for(int pos=0;pos<length;) { int n=std::min(137,length-pos);juce::AudioBuffer<float> b(2,n);
        for(int i=0;i<n;++i){b.setSample(0,i,input[pos+i]);b.setSample(1,i,input[pos+i]);}
        p.processBlock(b,midi);for(int i=0;i<n;++i)output[pos+i]=b.getSample(0,i);pos+=n;
      }
      for(int i=0;i<length;++i)assert(std::abs(output[i]-(i<delay?0.f:input[i-delay]))<1e-6f);
    }
    // Character at 100% is substantially different from 0% in wet output.
    std::vector<float> characterOut[2];
    for(int setting=0;setting<2;++setting) {
      set(p,"character",setting?100.f:0.f);p.prepareToPlay(48000,128);
      for(int pos=0;pos<24000;) {int n=std::min(128,24000-pos);juce::AudioBuffer<float> b(2,n);
       for(int i=0;i<n;++i){float v=float(.2*std::sin(2*3.141592653589793*1000*(pos+i)/48000));b.setSample(0,i,v);b.setSample(1,i,v);}
       p.processBlock(b,midi);for(int i=0;i<n;++i)characterOut[setting].push_back(b.getSample(0,i));pos+=n;
      }
    }
    double characterDifference=0;for(int i=12000;i<24000;++i)characterDifference+=std::pow(characterOut[0][i]-characterOut[1][i],2);
    assert(std::sqrt(characterDifference/12000)>.03);
    set(p,"character",0);set(p,"pitch",3);
    // The three wet transient modes are functional and stable; all run on
    // the same pitch engine, without claiming transient reconstruction.
    std::vector<float> modes[3];
    constexpr int modeLength=48000;
    for(int mode=0;mode<3;++mode) {
        set(p,"mode",float(mode)); p.prepareToPlay(48000,128);
        modes[mode].reserve(modeLength);
        for(int pos=0;pos<modeLength;) {
            const int n=std::min(137,modeLength-pos); juce::AudioBuffer<float> b(2,n);
            for(int i=0;i<n;++i) {
                const int phase=(pos+i)%4800;
                const float sample=phase<700 ? float(.3*std::sin(2*3.141592653589793*220*(pos+i)/48000)) : 0.f;
                b.setSample(0,i,sample); b.setSample(1,i,sample*.5f);
            }
            p.processBlock(b,midi);
            for(int i=0;i<n;++i){assert(std::isfinite(b.getSample(0,i)));modes[mode].push_back(b.getSample(0,i));}
            pos+=n;
        }
    }
    double softDiff=0,punchDiff=0;
    for(int i=0;i<modeLength;++i) { softDiff=std::max(softDiff,std::abs(double(modes[0][i]-modes[1][i]))); punchDiff=std::max(punchDiff,std::abs(double(modes[0][i]-modes[2][i]))); }
    assert(softDiff>1e-5 && punchDiff>1e-5);
    set(p,"mode",0);
    // Stereo Link uses distinct linked/apart engine configurations. This
    // comparison is functional only, not a phase-coherence quality verdict.
    std::vector<float> linkOutput[2];
    for(int linked=0;linked<2;++linked) {
        set(p,"stereo_link",float(linked)); p.prepareToPlay(48000,128);
        for(int pos=0;pos<48000;) {
            const int n=std::min(137,48000-pos); juce::AudioBuffer<float> b(2,n);
            for(int i=0;i<n;++i) {
                b.setSample(0,i,float(.2*std::sin(2*3.141592653589793*220*(pos+i)/48000)));
                b.setSample(1,i,float(.16*std::sin(2*3.141592653589793*337*(pos+i)/48000)));
            }
            p.processBlock(b,midi);
            for(int i=0;i<n;++i) linkOutput[linked].push_back(b.getSample(0,i));
            pos+=n;
        }
    }
    double linkDiff=0;
    for(int i=24000;i<48000;++i) linkDiff=std::max(linkDiff,std::abs(double(linkOutput[0][i]-linkOutput[1][i])));
    assert(linkDiff>1e-5);
    set(p,"stereo_link",1);
    // Wet 0% width produces a mono stereo output without affecting dry mix.
    set(p,"stereo_width",0); set(p,"pitch",0); set(p,"mix",100);
    p.prepareToPlay(48000,128);
    for(int pos=0;pos<48000;pos+=128) {
        juce::AudioBuffer<float> b(2,128);
        for(int i=0;i<128;++i) {
            b.setSample(0,i,float(0.2*std::sin(2*3.141592653589793*220*(pos+i)/48000)));
            b.setSample(1,i,0.0f);
        }
        p.processBlock(b,midi);
        for(int i=0;i<128;++i) assert(near(b.getSample(0,i),b.getSample(1,i)));
    }
    set(p,"mix",0); set(p,"stereo_width",0); p.prepareToPlay(48000,128);
    juce::AudioBuffer<float> dryTest(2,p.getLatencySamples()+1); dryTest.clear();
    dryTest.setSample(0,0,0.75f); dryTest.setSample(1,0,-0.25f);
    p.processBlock(dryTest,midi);
    assert(near(dryTest.getSample(0,p.getLatencySamples()),0.75f));
    assert(near(dryTest.getSample(1,p.getLatencySamples()),-0.25f));
    // Host reset clears all delayed dry/wet history, preserves settings and
    // accepts repeated resets before the next callback.
    set(p,"mix",100); set(p,"pitch",3); set(p,"formant",1); set(p,"bypass",0);
    p.prepareToPlay(48000,128);
    assert(p.getTailLengthSeconds() >= 0.5 + double(p.getLatencySamples()) / 48000.0);
    juce::AudioBuffer<float> signal(2,137);
    for (int block=0; block<90; ++block) {
        for (int ch=0; ch<2; ++ch) for (int i=0; i<137; ++i) signal.setSample(ch,i,0.3f);
        p.processBlock(signal,midi);
    }
    const float pitchBefore=param(p,"pitch").getValue(), formantBefore=param(p,"formant").getValue();
    p.reset(); p.reset();
    for (int block=0; block<100; ++block) {
        signal.clear(); p.processBlock(signal,midi);
        for (int ch=0; ch<2; ++ch) for (int i=0; i<137; ++i) assert(std::abs(signal.getSample(ch,i)) < 1e-9f);
    }
    assert(near(param(p,"pitch").getValue(),pitchBefore));
    assert(near(param(p,"formant").getValue(),formantBefore));
    // Repeat for delayed dry bypass history.
    set(p,"bypass",1); p.prepareToPlay(48000,128);
    signal.clear(); signal.setSample(0,0,0.5f); signal.setSample(1,0,0.5f); p.processBlock(signal,midi);
    p.reset();
    for(int block=0;block<100;++block) {
        signal.clear(); p.processBlockBypassed(signal,midi);
        for (int ch=0; ch<2; ++ch) for (int i=0; i<137; ++i) assert(signal.getSample(ch,i)==0.0f);
    }
    // Out-of-range finite host audio and non-finite values must be rejected
    // on the actual processor path before wet state or dry/bypass delays.
    // Two identical processors see the same regular input, with the dirty
    // one receiving bad samples and the reference receiving zero instead.
    {
        HalcyonProcessor actual, reference;
        for (auto* instance : {&actual,&reference}) {
            instance->setPlayConfigDetails(2,2,48000,128);
            set(*instance,"pitch",7);set(*instance,"character",0);
            set(*instance,"mix",100);set(*instance,"mode",0);
            instance->prepareToPlay(48000,128);
        }
        double recovered=0;
        for (int pos=0;pos<96000;pos+=128) {
            juce::AudioBuffer<float> dirty(2,128),clean(2,128);
            for (int ch=0;ch<2;++ch) for(int i=0;i<128;++i) {
                const int t=pos+i;
                const float regular=float(.2*std::sin(6.283185307179586*(220+ch*110)*t/48000));
                const bool bad=t>=24000 && t<24512;
                dirty.setSample(ch,i,bad ? (ch ? -1e30f : std::numeric_limits<float>::max()) : regular);
                clean.setSample(ch,i,bad ? 0.f : regular);
            }
            actual.processBlock(dirty,midi);reference.processBlock(clean,midi);
            for (int ch=0;ch<2;++ch) for(int i=0;i<128;++i) {
                assert(std::isfinite(dirty.getSample(ch,i)));
                assert(std::abs(dirty.getSample(ch,i)-clean.getSample(ch,i))<1e-5f);
                if(pos>72000) recovered+=double(dirty.getSample(ch,i))*dirty.getSample(ch,i);
            }
        }
        assert(recovered>1);
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    assert(editor && editor->getWidth()==765 && editor->getHeight()==544);
    auto find = [&](const char* id) { auto* c=editor->findChildWithID(id); assert(c); return c; };
    for (const char* id : {"pitch", "pitch_value", "fine", "mix", "character", "formant",
                           "stereo_width", "mode", "bypass", "stereo_link", "input", "output",
                           "preset_load", "preset_save", "advanced"}) (void)find(id);
    auto* advancedButton=dynamic_cast<juce::TextButton*>(find("advanced")); assert(advancedButton);
    assert(!find("input")->isVisible() && !find("output")->isVisible() && !find("stereo_link")->isVisible());
    assert(find("pitch")->isVisible() && find("pitch_value")->isVisible());
    advancedButton->onClick();
    assert(find("input")->isVisible() && find("output")->isVisible() && find("stereo_link")->isVisible());
    assert(!find("pitch")->isVisible() && find("pitch_value")->isVisible());
    advancedButton->onClick();
    assert(find("pitch")->isVisible() && !find("input")->isVisible());
    auto* value=dynamic_cast<juce::Label*>(find("pitch_value"));assert(value);
    set(p,"pitch",3); assert(value->getText()=="+3 st");
    auto* animatedPitch=dynamic_cast<AnimatedSlider*>(find("pitch"));assert(animatedPitch);
    const float before=animatedPitch->visualPosition();
    value->setText("-5 st",juce::sendNotificationSync);
    assert(near(param(p,"pitch").convertFrom0to1(param(p,"pitch").getValue()),-5.f));
    const float target=float(animatedPitch->valueToProportionOfLength(animatedPitch->getValue()));
    assert(std::abs(before-target)>.05f);
    assert(animatedPitch->visualPosition()==before); // no change to the host parameter is delayed
    animatedPitch->advanceAnimation(1.0/60.0);
    assert(std::abs(animatedPitch->visualPosition()-target)<std::abs(before-target));
    for(int i=0;i<100;++i)animatedPitch->advanceAnimation(1.0/60.0);
    assert(std::abs(animatedPitch->visualPosition()-target)<1.e-4f);
    assert(near(param(p,"pitch").convertFrom0to1(param(p,"pitch").getValue()),-5.f));
    auto* formantButton=dynamic_cast<AnimatedToggle*>(find("formant"));assert(formantButton);
    formantButton->setToggleState(false,juce::sendNotificationSync);
    assert(near(param(p,"formant").getValue(),0.f));
    assert(formantButton->visualState()==1.f);
    formantButton->advanceAnimation(1.0/60.0);
    assert(formantButton->visualState()>0.f && formantButton->visualState()<1.f);
    for(int i=0;i<100;++i) formantButton->advanceAnimation(1.0/60.0);
    assert(formantButton->visualState()==0.f);
    auto* bypassButton=dynamic_cast<juce::ToggleButton*>(find("bypass"));assert(bypassButton);
    bypassButton->setToggleState(false,juce::sendNotificationSync);
    assert(near(param(p,"bypass").getValue(),0.f));
    auto* choice=dynamic_cast<juce::ComboBox*>(find("mode"));assert(choice);
    choice->setSelectedId(3,juce::sendNotificationSync);
    assert(near(param(p,"mode").convertFrom0to1(param(p,"mode").getValue()),2.f));
    // Render to an offscreen image to exercise the embedded assets and the
    // full look-and-feel, without requiring a host window or desktop capture.
    juce::Image snapshot(juce::Image::ARGB,765,544,true,juce::SoftwareImageType());
    { juce::Graphics graphics(snapshot);editor->paintEntireComponent(graphics,true); }
    assert(snapshot.getPixelAt(383,68).getAlpha()>0);
    assert(snapshot.getPixelAt(85,255).getBrightness()>.05f);
    // No hard-edged rectangular backing behind the header buttons.
    for (int y : {15,44,48})
        assert(std::abs(snapshot.getPixelAt(449,y).getBrightness()-snapshot.getPixelAt(452,y).getBrightness())<.09f);
    // Parent-space transform must preserve pointer hit-testing at the scaled centre.
    auto* mixControl=find("mix");
    // The offscreen editor starts hidden; getComponentAt ignores hidden roots.
    editor->setVisible(true);
    const auto editorPoint=editor->getLocalPoint(mixControl,mixControl->getLocalBounds().toFloat().getCentre());
    assert(std::abs(editorPoint.x-623.9f)<.1f && std::abs(editorPoint.y-174.25f)<.1f);
    auto* hit=editor->getComponentAt(editorPoint);
    assert(hit==mixControl || mixControl->isParentOf(hit));
    editor->setVisible(false);
    const auto snapshotDir=juce::SystemStats::getEnvironmentVariable("HALCYON_UI_SNAPSHOT_DIR",{});
    if (snapshotDir.isNotEmpty()) {
        juce::MemoryOutputStream data;juce::PNGImageFormat png;
        assert(png.writeImageToStream(snapshot,data));
#if defined(HALCYON_PRECISION_ENGINE)
        const auto name="precision.png";
#else
        const auto name="main.png";
#endif
        assert(juce::File(snapshotDir).getChildFile(name).replaceWithData(data.getData(),data.getDataSize()));
    }
    // Reusing an instance after a host layout change must still align dry
    // audio correctly; mono does not retain the unused delay channels.
    editor.reset();
    set(p,"input",0);set(p,"output",0);set(p,"mix",0);set(p,"bypass",0);
    for (int channels : {1,2,1}) {
        p.releaseResources();p.setPlayConfigDetails(channels,channels,48000,128);p.prepareToPlay(48000,128);
        const int latency=p.getLatencySamples();
        juce::AudioBuffer<float> block(channels,latency+64);block.clear();
        for (int ch=0;ch<channels;++ch) block.setSample(ch,0,.25f);
        p.processBlock(block,midi);
        for(int ch=0;ch<channels;++ch) for(int i=0;i<latency+64;++i)
            assert(near(block.getSample(ch,i),i==latency?.25f:0.f));
    }

}
