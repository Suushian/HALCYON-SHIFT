#include "PluginProcessor.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>

static bool near(float a, float b) { return std::abs(a - b) < 0.0001f; }
int main() {
    HalcyonProcessor p;
    p.setPlayConfigDetails(2, 2, 48000, 512);
    p.prepareToPlay(48000, 512);
    auto* gain = p.getParameters()[0];
    auto* bypass = p.getBypassParameter();
    assert(gain && bypass);
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 512; ++i) buffer.setSample(ch, i, 0.25f);
    p.processBlock(buffer, midi);
    assert(near(buffer.getSample(0, 511), 0.25f));
    // The first parameter is Input (dB), whose upper end is +24 dB.
    gain->setValueNotifyingHost(1.0f);
    p.processBlock(buffer, midi);
    assert(buffer.getSample(0, 511) > 1.0f);
    juce::MemoryBlock state;
    p.getStateInformation(state);
    assert(state.getSize() > 0);
    HalcyonProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    assert(near(restored.getParameters()[0]->getValue(), 1.0f));
    // By the end of the 10ms fade, bypass is the untrimmed signal.
    bypass->setValueNotifyingHost(1.0f);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 512; ++i) buffer.setSample(ch, i, 0.25f);
    p.processBlock(buffer, midi);
    assert(near(buffer.getSample(0, 511), 0.25f));
    p.releaseResources();
}
