#include "PluginProcessor.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <algorithm>
#include <vector>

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
    set(p,"input",-6); set(p,"output",4); set(p,"mix",42); set(p,"character",17); set(p,"bypass",1);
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
    tree.setProperty("schemaVersion",1,nullptr);
    auto checkRejected = [&](const juce::ValueTree& invalid) {
        auto xml=invalid.createXml(); assert(xml != nullptr);
        juce::MemoryBlock data; juce::AudioProcessor::copyXmlToBinary(*xml,data);
        assert(!p.applyPresetData(data.getData(),int(data.getSize())));
        for (int i=0; i<p.getParameters().size(); ++i) assert(near(expected[static_cast<size_t>(i)],p.getParameters()[i]->getValue()));
    };
    { auto bad=tree.createCopy(); bad.setProperty("schemaVersion",2,nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.removeChild(0,nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.getChild(1).setProperty("id",bad.getChild(0).getProperty("id"),nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.getChild(0).setProperty("value","invalid",nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.getChild(0).setProperty("value",1000000,nullptr); checkRejected(bad); }
    { auto bad=tree.createCopy(); bad.getChild(0).setProperty("value","nan",nullptr); checkRejected(bad); }
    assert(!p.applyPresetData(nullptr,0));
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
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    assert(editor && editor->getWidth()==760 && editor->getHeight()==520);
}
