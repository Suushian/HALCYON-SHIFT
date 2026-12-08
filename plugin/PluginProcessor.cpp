#include "PluginProcessor.h"
#include <cmath>

namespace {
float finiteOr(float v, float fallback) noexcept { return std::isfinite(v) ? v : fallback; }
float dbGain(float db) noexcept {
    return juce::Decibels::decibelsToGain(juce::jlimit(-24.0f, 24.0f, finiteOr(db, 0.0f)));
}
}

juce::AudioProcessorValueTreeState::ParameterLayout HalcyonProcessor::createParameters() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"input", 1}, "Input (dB)",
        juce::NormalisableRange<float>{-24.0f, 24.0f, 0.1f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"output", 1}, "Output (dB)",
        juce::NormalisableRange<float>{-24.0f, 24.0f, 0.1f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"bypass", 1}, "Bypass", false));
    return layout;
}
HalcyonProcessor::HalcyonProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "HALCYON_STATE", createParameters()),
      input(parameters.getRawParameterValue("input")), output(parameters.getRawParameterValue("output")),
      bypass(parameters.getRawParameterValue("bypass")) {}

bool HalcyonProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
    const auto in = layout.getMainInputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && in == layout.getMainOutputChannelSet();
}
void HalcyonProcessor::prepareToPlay(double sampleRate, int) {
    if (!std::isfinite(sampleRate) || sampleRate <= 0.0) sampleRate = 48000.0;
    inputGain.reset(sampleRate, 0.01);
    outputGain.reset(sampleRate, 0.01);
    bypassMix.reset(sampleRate, 0.01);
    inputGain.setCurrentAndTargetValue(dbGain(input->load()));
    outputGain.setCurrentAndTargetValue(dbGain(output->load()));
    bypassMix.setCurrentAndTargetValue(bypass->load() >= 0.5f ? 1.0f : 0.0f);
    setLatencySamples(0);
}
void HalcyonProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    render(buffer, false);
}
void HalcyonProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    render(buffer, true);
}
void HalcyonProcessor::render(juce::AudioBuffer<float>& buffer, bool hostBypass) noexcept {
    juce::ScopedNoDenormals noDenormals;
    inputGain.setTargetValue(dbGain(input->load()));
    outputGain.setTargetValue(dbGain(output->load()));
    bypassMix.setTargetValue(hostBypass || bypass->load() >= 0.5f ? 1.0f : 0.0f);
    const int channels = juce::jmin(buffer.getNumChannels(), getTotalNumInputChannels());
    for (int channel = channels; channel < buffer.getNumChannels(); ++channel) buffer.clear(channel, 0, buffer.getNumSamples());
    for (int i = 0; i < buffer.getNumSamples(); ++i) {
        const float gain = inputGain.getNextValue() * outputGain.getNextValue();
        const float dry = bypassMix.getNextValue();
        for (int ch = 0; ch < channels; ++ch) {
            auto* data = buffer.getWritePointer(ch);
            const float sample = finiteOr(data[i], 0.0f);
            data[i] = finiteOr(sample * (gain * (1.0f - dry) + dry), 0.0f);
        }
    }
}
juce::AudioProcessorEditor* HalcyonProcessor::createEditor() {
    return new juce::GenericAudioProcessorEditor(*this);
}
void HalcyonProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = parameters.copyState();
    state.setProperty("schemaVersion", 1, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}
void HalcyonProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size)) {
        if (xml->hasTagName("HALCYON_STATE") && xml->getIntAttribute("schemaVersion", 0) == 1)
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
    }
}
juce::AudioProcessorParameter* HalcyonProcessor::getBypassParameter() const {
    return parameters.getParameter("bypass");
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HalcyonProcessor(); }
