#include "PitchVariants.h"
#include <algorithm>
#include <stdexcept>

namespace halcyon {
unsigned PitchVariants::diagnosticCount() const noexcept { unsigned sum=0; for (int i=0; i<variants_; ++i) sum+=engines_[i].diagnosticCount(); return sum; }
void PitchVariants::prepare(int rate, int channels, float pitch, bool formant,
                            bool mediumWindow, bool stereoLinked) {
    if (rate < 8000 || rate > 192000 || channels < 1 || channels > 2)
        throw std::invalid_argument("unsupported sample rate or channel count");
    channels_ = channels;
    // In mono, linked/apart are equivalent. Avoid two redundant engines.
    variants_ = channels == 1 ? 2 : 4;
    latency_ = 0;
    for (int i=0; i<variants_; ++i) {
        const bool medium = i & 1;
        const bool linked = channels == 1 || !(i & 2);
        engines_[i].prepare(rate, channels, pitch, formant, medium, linked, i*128);
        latency_ = std::max(latency_, engines_[i].latencySamples());
    }
    for (int i=0; i<variants_; ++i) {
        const int delay = latency_ - engines_[i].latencySamples();
        alignLength_[i] = delay + 1;
        alignWrite_[i] = 0;
        for (int ch=0; ch<channels_; ++ch) alignment_[i][ch].assign(alignLength_[i], 0.0f);
    }
    window_.length = link_.length = std::max(1, int(rate * 0.03));
    window_.reset(mediumWindow ? 1.0f : 0.0f);
    link_.reset(stereoLinked ? 0.0f : 1.0f);
}
void PitchVariants::reset(float pitch, bool formant, bool mediumWindow, bool stereoLinked) noexcept {
    for (int i=0; i<variants_; ++i) {
        engines_[i].reset(pitch,formant);
        for (int ch=0; ch<channels_; ++ch) std::fill(alignment_[i][ch].begin(),alignment_[i][ch].end(),0.0f);
        alignWrite_[i] = 0;
    }
    window_.reset(mediumWindow ? 1.0f : 0.0f);
    link_.reset(stereoLinked ? 0.0f : 1.0f);
}
void PitchVariants::process(const float* const* input, float* const* output, int samples,
                            float pitch, bool formant, bool mediumWindow, bool stereoLinked) noexcept {
    if (!variants_ || !input || !output || samples <= 0) return;
    for (int ch=0; ch<channels_; ++ch) if (!input[ch] || !output[ch]) return;
    window_.set(mediumWindow ? 1.0f : 0.0f);
    link_.set(stereoLinked ? 0.0f : 1.0f);
    for (int start=0; start<samples;) {
        const int count = std::min(chunkSize,samples-start);
        const float* inputs[] = {input[0]+start, channels_ == 2 ? input[1]+start : nullptr};
        for (int v=0; v<variants_; ++v) {
            float* outputs[] = {wet_[v][0].data(),wet_[v][1].data()};
            engines_[v].process(inputs, outputs, count, pitch, formant);
        }
        for (int i=0; i<count; ++i) {
            const float w=window_.next(), l=link_.next();
            float aligned[4][2]{};
            for (int v=0; v<variants_; ++v) {
                const int read=(alignWrite_[v]+1)%alignLength_[v];
                for (int ch=0; ch<channels_; ++ch) {
                    auto& ring=alignment_[v][ch];
                    ring[alignWrite_[v]]=wet_[v][ch][i];
                    aligned[v][ch]=ring[read];
                }
                alignWrite_[v]=read;
            }
            for (int ch=0; ch<channels_; ++ch) {
                const float together=aligned[0][ch]*(1.0f-w)+aligned[1][ch]*w;
                const float apart=channels_ == 1 ? together : aligned[2][ch]*(1.0f-w)+aligned[3][ch]*w;
                output[ch][start+i]=together*(1.0f-l)+apart*l;
            }
        }
        start += count;
    }
}
}
