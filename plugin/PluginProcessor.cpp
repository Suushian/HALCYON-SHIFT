#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/StereoWidth.h"
#include "dsp/AudioSafety.h"
#include <cmath>
#include <charconv>
#include <system_error>

namespace {
float finiteOr(float v, float fallback) noexcept { return std::isfinite(v) ? v : fallback; }
int safeMode(float v) noexcept { return int(std::round(juce::jlimit(0.0f, 2.0f, finiteOr(v, 0.0f)))); }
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
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID{"stereo_width", 1}, "Stereo Width (%)",
        juce::NormalisableRange<float>{0.0f, 200.0f, 0.1f}, 100.0f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{"mode", 1}, "Transient Mode",
        juce::StringArray{"Neutral", "Soft", "Punch"}, 0));
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{"stereo_link", 1}, "Stereo Link", true));
    return layout;
}
HalcyonProcessor::HalcyonProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "HALCYON_STATE", createParameters()),
      input(parameters.getRawParameterValue("input")), output(parameters.getRawParameterValue("output")),
      bypass(parameters.getRawParameterValue("bypass")), pitch(parameters.getRawParameterValue("pitch")),
      fine(parameters.getRawParameterValue("fine")), mix(parameters.getRawParameterValue("mix")),
      character(parameters.getRawParameterValue("character")), formant(parameters.getRawParameterValue("formant")),
      stereoWidth(parameters.getRawParameterValue("stereo_width")), mode(parameters.getRawParameterValue("mode")),
      stereoLink(parameters.getRawParameterValue("stereo_link")) {}
HalcyonProcessor::~HalcyonProcessor() { stopTimer(); }
void HalcyonProcessor::releaseResources() { stopTimer(); pitchDetector.release(); }
void HalcyonProcessor::timerCallback() {
    if (pitchEngine.hasApartEngine() || apartUnavailable) return;
    if (stereoLink->load(std::memory_order_relaxed) >= 0.5f) return;
    const int rate = preparedSampleRate.load(std::memory_order_relaxed);
    if (rate <= 0 || preparedChannels != 2) return;
    const float transpose = finiteOr(pitch->load(), 0.0f) + finiteOr(fine->load(), 0.0f) / 100.0f;
    if (!pitchEngine.ensureApartEngine(rate, preparedChannels, transpose, formant->load() >= 0.5f))
        apartUnavailable = true; // keep processing linked rather than retrying
}

bool HalcyonProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
    const auto in = layout.getMainInputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
        && in == layout.getMainOutputChannelSet();
}
void HalcyonProcessor::prepareToPlay(double sampleRate, int) {
    // An unsupported host rate/layout must not throw across the plug-in ABI,
    // nor be silently processed at a different rate. Silence and report it.
    const int channels = getTotalNumInputChannels();
    if (!std::isfinite(sampleRate) || sampleRate < 8000.0 || sampleRate > 192000.0 || channels < 1 || channels > 2) {
        configurationSupported.store(false, std::memory_order_relaxed);
        delayLength = preparedChannels = 0;
        preparedSampleRate.store(0, std::memory_order_relaxed);
        pitchDetector.release();
        inputPeak.clear(); outputPeak.clear(); waveform.clear();
        setLatencySamples(0); tailSeconds.store(0.0, std::memory_order_relaxed);
        return;
    }
    preparedChannels = channels;
    preparedSampleRate.store(int(sampleRate), std::memory_order_relaxed);
    apartUnavailable = false;
    // Low-rate message-thread poll; the audio thread never allocates.
    startTimer(100);
    inputPeak.clear(); outputPeak.clear();
    waveform.prepare(sampleRate);
    resetRequested.store(false, std::memory_order_release);
    inputGain.reset(sampleRate, 0.01);
    outputGain.reset(sampleRate, 0.01);
    bypassMix.reset(sampleRate, 0.01);
    mixValue.reset(sampleRate, 0.01);
    characterValue.reset(sampleRate, 0.01);
    widthValue.reset(sampleRate, 0.01);
    inputGain.setCurrentAndTargetValue(dbGain(input->load()));
    outputGain.setCurrentAndTargetValue(dbGain(output->load()));
    bypassMix.setCurrentAndTargetValue(bypass->load() >= 0.5f ? 1.0f : 0.0f);
    mixValue.setCurrentAndTargetValue(juce::jlimit(0.0f, 1.0f, finiteOr(mix->load(), 100.0f) / 100.0f));
    characterValue.setCurrentAndTargetValue(juce::jlimit(0.0f, 1.0f, finiteOr(character->load(), 25.0f) / 100.0f));
    widthValue.setCurrentAndTargetValue(juce::jlimit(0.0f, 2.0f, finiteOr(stereoWidth->load(), 100.0f) / 100.0f));
    transientMode.prepare(sampleRate, safeMode(mode->load()));
    characterStage.reset();
    pitchDetector.prepare(int(sampleRate));
    pitchEngine.prepare(int(sampleRate), getTotalNumInputChannels(),
                        finiteOr(pitch->load(), 0.0f) + finiteOr(fine->load(), 0.0f) / 100.0f,
                        formant->load() >= 0.5f, stereoLink->load() >= 0.5f);
    const int delay = pitchEngine.latencySamples();
    setLatencySamples(delay);
    // Conservative tail allowance beyond the fixed latency; host behaviour and
    // listening across sources still require validation.
    tailSeconds.store(0.5 + double(delay) / sampleRate, std::memory_order_relaxed);
    delayLength = delay + 1; delayWrite = 0;
    for (int ch=0; ch<2; ++ch) {
        if (ch < preparedChannels) {
            rawDelay[ch].assign(static_cast<size_t>(delayLength), 0.0f);
            trimDelay[ch].assign(static_cast<size_t>(delayLength), 0.0f);
        } else {
            std::vector<float>().swap(rawDelay[ch]);
            std::vector<float>().swap(trimDelay[ch]);
        }
    }
    configurationSupported.store(true, std::memory_order_relaxed);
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
    widthValue.setTargetValue(juce::jlimit(0.0f, 2.0f, finiteOr(stereoWidth->load(), 100.0f) / 100.0f));
    const float transpose = finiteOr(pitch->load(), 0.0f) + finiteOr(fine->load(), 0.0f)/100.0f;
    const bool preserve = formant->load() >= 0.5f;
    const bool linked = stereoLink->load() >= 0.5f;
    if (resetRequested.exchange(false, std::memory_order_acq_rel)) {
        pitchEngine.reset(transpose, preserve, linked);
        transientMode.reset(safeMode(mode->load()));
        characterStage.reset();
        for (auto& ring : rawDelay) std::fill(ring.begin(), ring.end(), 0.0f);
        for (auto& ring : trimDelay) std::fill(ring.begin(), ring.end(), 0.0f);
        delayWrite = 0;
        inputGain.setCurrentAndTargetValue(dbGain(input->load()));
        outputGain.setCurrentAndTargetValue(dbGain(output->load()));
        bypassMix.setCurrentAndTargetValue(hostBypass || bypass->load() >= 0.5f ? 1.0f : 0.0f);
        mixValue.setCurrentAndTargetValue(juce::jlimit(0.0f, 1.0f, finiteOr(mix->load(), 100.0f) / 100.0f));
        characterValue.setCurrentAndTargetValue(juce::jlimit(0.0f, 1.0f, finiteOr(character->load(), 25.0f) / 100.0f));
        widthValue.setCurrentAndTargetValue(juce::jlimit(0.0f, 2.0f, finiteOr(stereoWidth->load(), 100.0f) / 100.0f));
        inputPeak.clear(); outputPeak.clear(); waveform.clear();
        pitchDetector.reset();
    }
    const bool captureWaveform=waveformViewers.load(std::memory_order_acquire)>0;
    if (captureWaveform) {
        const auto generation=waveformGeneration.load(std::memory_order_acquire);
        if (generation!=seenWaveformGeneration) { waveform.clear(); seenWaveformGeneration=generation; }
    }
    transientMode.setMode(safeMode(mode->load()));
    const int channels = juce::jmin(buffer.getNumChannels(), getTotalNumInputChannels(), 2);
    float inPeak = 0.0f, outPeak = 0.0f;
    for (int channel = channels; channel < buffer.getNumChannels(); ++channel) buffer.clear(channel, 0, buffer.getNumSamples());
    for (int start = 0; start < buffer.getNumSamples(); start += chunkSize) {
        const int count = juce::jmin(chunkSize, buffer.getNumSamples()-start);
        for (int i=0; i<count; ++i) {
            const float gain = inputGain.getNextValue();
            for (int ch=0; ch<preparedChannels; ++ch) {
                const float raw = ch < channels ? halcyon::safeAudioSample(buffer.getSample(ch,start+i)) : 0.f;
                rawBuffer[ch][i] = raw; trimBuffer[ch][i] = halcyon::safeAudioSample(raw * gain);
                inPeak = std::max(inPeak, std::abs(raw));
            }
        }
        // Analyse the untouched input so the display follows the source pitch;
        // the UI applies the current transpose to show the shifted note.
        pitchDetector.push(rawBuffer[0].data(),
                           preparedChannels == 2 ? rawBuffer[1].data() : nullptr, count);
        const float* inputs[] = {trimBuffer[0].data(),trimBuffer[1].data()};
        float* outputs[] = {wetBuffer[0].data(),wetBuffer[1].data()};
        // Once bypass or Mix=0 has fully settled, no wet signal can be heard:
        // the engine bank can park every shifter until it is needed again.
        const bool bypassed = bypassMix.getCurrentValue() >= 1.0f && bypassMix.getTargetValue() >= 1.0f;
        const bool mixFullyDry = mixValue.getCurrentValue() <= 0.0f && mixValue.getTargetValue() <= 0.0f;
        pitchEngine.process(inputs, outputs, count, transpose, preserve, linked, !(bypassed || mixFullyDry));
        for (int i=0; i<count; ++i) {
            const float blend = mixValue.getNextValue();
            const float colour = characterValue.getNextValue();
            const float width = widthValue.getNextValue();
            const float outGain = outputGain.getNextValue();
            const float dryBypass = bypassMix.getNextValue();
            const int next = delayWrite + 1;
            const int read = next == delayLength ? 0 : next;
            float wetFrame[2]{};
            for (int ch=0; ch<preparedChannels; ++ch) {
                rawDelay[ch][delayWrite]=rawBuffer[ch][i];
                trimDelay[ch][delayWrite]=trimBuffer[ch][i];
                const float wet = finiteOr(wetBuffer[ch][i],0.0f);
                wetFrame[ch] = characterStage.process(wet, colour, ch);
            }
            transientMode.process(wetFrame[0], wetFrame[1], preparedChannels);
            if (preparedChannels == 2) halcyon::applyStereoWidth(wetFrame[0], wetFrame[1], width);
            float waveformFrame[2]{};
            for (int ch=0; ch<preparedChannels; ++ch) {
                const float raw = rawDelay[ch][read], dry = trimDelay[ch][read];
                const float processed = (dry*(1.0f-blend)+wetFrame[ch]*blend)*outGain;
                const float sample = finiteOr(processed*(1.0f-dryBypass)+raw*dryBypass,0.0f);
                if (ch < channels) {
                    outPeak = std::max(outPeak, std::abs(sample));
                    buffer.setSample(ch,start+i,sample);
                    waveformFrame[ch] = sample;
                }
            }
            if (captureWaveform) waveform.push(waveformFrame[0], waveformFrame[1], channels);
            delayWrite = read;
        }
    }
    inputPeak.add(inPeak);
    outputPeak.add(outPeak);
}
juce::AudioProcessorEditor* HalcyonProcessor::createEditor() {
    return new HalcyonEditor(*this);
}
void HalcyonProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = parameters.copyState();
    state.setProperty("schemaVersion", 4, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}
void HalcyonProcessor::setStateInformation(const void* data, int size) {
    // Host project state uses the same schema as preset files. Validate the
    // entire tree before applying it, so corrupt state cannot partially alter
    // parameters or inject invalid values on project recall.
    (void) applyPresetData(data, size);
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
    if (!xml || !xml->hasTagName("HALCYON_STATE")) return false;
    const int version = xml->getIntAttribute("schemaVersion", 0);
    if (version != 1 && version != 2 && version != 3 && version != 4) return false;
    auto tree = juce::ValueTree::fromXml(*xml);
    const int expected = getParameters().size() - (version == 1 ? 3 : version == 2 ? 2 : version == 3 ? 1 : 0);
    if (!tree.isValid() || tree.getNumChildren() != expected) return false;
    juce::StringArray seen;
    for (const auto child : tree) {
        if (!child.hasType("PARAM") || !child.hasProperty("id") || !child.hasProperty("value") || child.getNumChildren() != 0)
            return false;
        const auto id = child.getProperty("id").toString();
        auto* parameter = parameters.getParameter(id);
        if (parameter == nullptr || seen.contains(id) || (version == 1 && id == "stereo_width") || (version < 3 && id == "mode") || (version < 4 && id == "stereo_link")) return false;
        seen.add(id);
        const auto valueText = child.getProperty("value").toString().toStdString();
        double value = 0.0;
        const auto result = std::from_chars(valueText.data(), valueText.data()+valueText.size(), value);
        if (result.ec != std::errc{} || result.ptr != valueText.data()+valueText.size() || !std::isfinite(value)) return false;
        const auto range = parameter->getNormalisableRange();
        if (value < range.start || value > range.end) return false;
        if (parameter->isBoolean() && value != 0.0 && value != 1.0) return false;
        if (id == "mode" && value != std::round(value)) return false;
    }
    if (version == 1) {
        juce::ValueTree width("PARAM");
        width.setProperty("id", "stereo_width", nullptr);
        width.setProperty("value", 100.0f, nullptr);
        tree.appendChild(width, nullptr);
    }
    if (version < 3) {
        juce::ValueTree modeValue("PARAM");
        modeValue.setProperty("id", "mode", nullptr);
        modeValue.setProperty("value", 0, nullptr);
        tree.appendChild(modeValue, nullptr);
    }
    if (version < 4) {
        juce::ValueTree linkValue("PARAM");
        linkValue.setProperty("id", "stereo_link", nullptr);
        linkValue.setProperty("value", 1, nullptr);
        tree.appendChild(linkValue, nullptr);
        tree.setProperty("schemaVersion", 4, nullptr);
    }
    parameters.replaceState(tree); // APVTS sends parameter changes to the host.
    return true;
}
juce::AudioProcessorParameter* HalcyonProcessor::getBypassParameter() const {
    return parameters.getParameter("bypass");
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HalcyonProcessor(); }
