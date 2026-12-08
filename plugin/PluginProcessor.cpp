#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <charconv>
#include <system_error>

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
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"pitch", 1}, "Pitch (st)",
        juce::NormalisableRange<float>{-12.0f, 12.0f, 1.0f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"fine", 1}, "Fine (cent)",
        juce::NormalisableRange<float>{-100.0f, 100.0f, 1.0f}, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"mix", 1}, "Mix (%)",
        juce::NormalisableRange<float>{0.0f, 100.0f, 0.1f}, 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"character", 1}, "Character (%)",
        juce::NormalisableRange<float>{0.0f, 100.0f, 0.1f}, 25.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"formant", 1}, "Preserve Formants", false));
    return layout;
}
HalcyonProcessor::HalcyonProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "HALCYON_STATE", createParameters()),
      input(parameters.getRawParameterValue("input")), output(parameters.getRawParameterValue("output")),
      bypass(parameters.getRawParameterValue("bypass")), pitch(parameters.getRawParameterValue("pitch")),
      fine(parameters.getRawParameterValue("fine")), mix(parameters.getRawParameterValue("mix")),
      character(parameters.getRawParameterValue("character")), formant(parameters.getRawParameterValue("formant")) {}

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
    mixValue.reset(sampleRate, 0.01);
    characterValue.reset(sampleRate, 0.01);
    inputGain.setCurrentAndTargetValue(dbGain(input->load()));
    outputGain.setCurrentAndTargetValue(dbGain(output->load()));
    bypassMix.setCurrentAndTargetValue(bypass->load() >= 0.5f ? 1.0f : 0.0f);
    mixValue.setCurrentAndTargetValue(juce::jlimit(0.0f, 1.0f, finiteOr(mix->load(), 100.0f) / 100.0f));
    characterValue.setCurrentAndTargetValue(juce::jlimit(0.0f, 1.0f, finiteOr(character->load(), 25.0f) / 100.0f));
    pitchEngine.prepare(int(sampleRate), getTotalNumInputChannels(),
                        finiteOr(pitch->load(), 0.0f) + finiteOr(fine->load(), 0.0f) / 100.0f,
                        formant->load() >= 0.5f);
    const int delay = pitchEngine.latencySamples();
    setLatencySamples(delay);
    delayLength = delay + 1; delayWrite = 0;
    for (auto& ring : rawDelay) ring.assign(static_cast<size_t>(delayLength), 0.0f);
    for (auto& ring : trimDelay) ring.assign(static_cast<size_t>(delayLength), 0.0f);
}
void HalcyonProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    render(buffer, false);
}
void HalcyonProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    render(buffer, true);
}
void HalcyonProcessor::render(juce::AudioBuffer<float>& buffer, bool hostBypass) noexcept {
    juce::ScopedNoDenormals noDenormals;
    if (delayLength == 0) { buffer.clear(); return; }
    inputGain.setTargetValue(dbGain(input->load()));
    outputGain.setTargetValue(dbGain(output->load()));
    bypassMix.setTargetValue(hostBypass || bypass->load() >= 0.5f ? 1.0f : 0.0f);
    mixValue.setTargetValue(juce::jlimit(0.0f, 1.0f, finiteOr(mix->load(), 100.0f) / 100.0f));
    characterValue.setTargetValue(juce::jlimit(0.0f, 1.0f, finiteOr(character->load(), 25.0f) / 100.0f));
    const float transpose = finiteOr(pitch->load(), 0.0f) + finiteOr(fine->load(), 0.0f)/100.0f;
    const bool preserve = formant->load() >= 0.5f;
    const int channels = juce::jmin(buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    float inPeak = 0.0f, outPeak = 0.0f;
    for (int channel = channels; channel < buffer.getNumChannels(); ++channel) buffer.clear(channel, 0, buffer.getNumSamples());
    for (int start = 0; start < buffer.getNumSamples(); start += chunkSize) {
        const int count = juce::jmin(chunkSize, buffer.getNumSamples()-start);
        for (int i=0; i<count; ++i) {
            const float gain = inputGain.getNextValue();
            for (int ch=0; ch<channels; ++ch) {
                const float raw = finiteOr(buffer.getSample(ch,start+i), 0.0f);
                rawBuffer[ch][i] = raw; trimBuffer[ch][i] = raw * gain;
                inPeak = std::max(inPeak, std::abs(raw));
            }
        }
        const float* inputs[] = {trimBuffer[0].data(),trimBuffer[1].data()};
        float* outputs[] = {wetBuffer[0].data(),wetBuffer[1].data()};
        pitchEngine.process(inputs, outputs, count, transpose, preserve);
        for (int i=0; i<count; ++i) {
            const float blend = mixValue.getNextValue();
            const float colour = characterValue.getNextValue();
            const float outGain = outputGain.getNextValue();
            const float dryBypass = bypassMix.getNextValue();
            const int read = (delayWrite + 1) % delayLength;
            for (int ch=0; ch<channels; ++ch) {
                rawDelay[ch][delayWrite]=rawBuffer[ch][i];
                trimDelay[ch][delayWrite]=trimBuffer[ch][i];
                const float raw = rawDelay[ch][read], dry = trimDelay[ch][read];
                const float wet = finiteOr(wetBuffer[ch][i],0.0f);
                // Preliminary soft saturation, unity small-signal slope, no noise.
                const float drive = 1.0f + 3.0f * colour;
                const float coloured = colour == 0.0f ? wet : wet * (1.0f-colour) + colour * std::tanh(drive*wet)/drive;
                const float processed = (dry*(1.0f-blend)+coloured*blend)*outGain;
                const float sample = finiteOr(processed*(1.0f-dryBypass)+raw*dryBypass,0.0f);
                outPeak = std::max(outPeak, std::abs(sample));
                buffer.setSample(ch,start+i,sample);
            }
            delayWrite = read;
        }
    }
    inputPeak.store(inPeak,std::memory_order_relaxed);
    outputPeak.store(outPeak,std::memory_order_relaxed);
}
juce::AudioProcessorEditor* HalcyonProcessor::createEditor() {
    return new HalcyonEditor(*this);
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
bool HalcyonProcessor::savePresetFile(const juce::File& file) {
    juce::MemoryBlock state;
    getStateInformation(state);
    return state.getSize() > 0 && file.replaceWithData(state.getData(), state.getSize());
}
bool HalcyonProcessor::loadPresetFile(const juce::File& file) {
    constexpr juce::int64 maxPresetSize = 1024 * 1024;
    const auto size = file.getSize();
    if (!file.existsAsFile() || size <= 0 || size > maxPresetSize) return false;
    juce::MemoryBlock data;
    if (!file.loadFileAsData(data) || data.getSize() != static_cast<size_t>(size)) return false;
    return applyPresetData(data.getData(), static_cast<int>(data.getSize()));
}
bool HalcyonProcessor::applyPresetData(const void* data, int size) {
    if (data == nullptr || size <= 0 || size > 1024 * 1024) return false;
    auto xml = getXmlFromBinary(data, size);
    if (!xml || !xml->hasTagName("HALCYON_STATE") || xml->getIntAttribute("schemaVersion", 0) != 1)
        return false;
    const auto tree = juce::ValueTree::fromXml(*xml);
    if (!tree.isValid() || tree.getNumChildren() != getParameters().size()) return false;
    juce::StringArray seen;
    for (const auto child : tree) {
        if (!child.hasType("PARAM") || !child.hasProperty("id") || !child.hasProperty("value") || child.getNumChildren() != 0)
            return false;
        const auto id = child.getProperty("id").toString();
        auto* parameter = parameters.getParameter(id);
        if (parameter == nullptr || seen.contains(id)) return false;
        seen.add(id);
        const auto valueText = child.getProperty("value").toString().toStdString();
        double value = 0.0;
        const auto result = std::from_chars(valueText.data(), valueText.data()+valueText.size(), value);
        if (result.ec != std::errc{} || result.ptr != valueText.data()+valueText.size() || !std::isfinite(value)) return false;
        const auto range = parameter->getNormalisableRange();
        if (value < range.start || value > range.end) return false;
        if (parameter->isBoolean() && value != 0.0 && value != 1.0) return false;
    }
    parameters.replaceState(tree); // APVTS sends parameter changes to the host.
    return true;
}
juce::AudioProcessorParameter* HalcyonProcessor::getBypassParameter() const {
    return parameters.getParameter("bypass");
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HalcyonProcessor(); }
