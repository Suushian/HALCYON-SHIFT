#include "PrecisionPitch.h"
#include "PitchSlew.h"
#include "AudioSafety.h"
#include <signalsmith-stretch/signalsmith-stretch.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace halcyon {
struct PrecisionPitch::Impl { signalsmith::stretch::SignalsmithStretch<float> engine{42}; };
PrecisionPitch::PrecisionPitch() = default;
PrecisionPitch::~PrecisionPitch() = default;
void PrecisionPitch::prepare(int rate,int channels,float semitones,bool formant) {
    if(rate<8000 || rate>192000 || channels<1 || channels>2) throw std::invalid_argument("unsupported sample rate or channel count");
    rate_=rate;channels_=channels;position_=0;currentPitch_=safePitch(semitones);formant_=formant;
    impl_=std::make_unique<Impl>();
    impl_->engine.configure(channels,int(rate*0.24),int(rate*0.03),true);
    impl_->engine.setTransposeSemitones(currentPitch_);
    impl_->engine.setFormantFactor(1.0f,formant_);
    latency_=impl_->engine.inputLatency()+impl_->engine.outputLatency()+blockSize;
    input_.assign(channels,std::vector<float>(blockSize)); output_=input_;
    for(int c=0;c<channels;++c) {inputs_[c]=input_[c].data();outputs_[c]=output_[c].data();}
    // Exercise formant and processing paths with nonzero audio before the
    // audio thread; zeros alone would take the engine's silence shortcut.
    for(int c=0;c<channels;++c) for(int i=0;i<blockSize;++i)
        input_[c][i]=0.1f*std::sin(float(i)*0.07f);
    for(int i=0;i<(rate/2)/blockSize;++i) impl_->engine.process(inputs_,blockSize,outputs_,blockSize);
    impl_->engine.setFormantFactor(1.0f,!formant_);
    for(int i=0;i<(rate/2)/blockSize;++i) impl_->engine.process(inputs_,blockSize,outputs_,blockSize);
    impl_->engine.reset();impl_->engine.setFormantFactor(1.0f,formant_);
    for(auto& ch:input_) std::fill(ch.begin(),ch.end(),0.0f);
    for(auto& ch:output_) std::fill(ch.begin(),ch.end(),0.0f);
}
void PrecisionPitch::release() noexcept {
    impl_.reset();
    std::vector<std::vector<float>>().swap(input_);
    std::vector<std::vector<float>>().swap(output_);
    channels_=latency_=0;
    for(int c=0;c<2;++c) {inputs_[c]=nullptr;outputs_[c]=nullptr;}
}
void PrecisionPitch::reset(float semitones,bool formant) noexcept {
    if(!impl_) return;
    currentPitch_=safePitch(semitones);formant_=formant;position_=0;
    impl_->engine.reset();impl_->engine.setTransposeSemitones(currentPitch_);impl_->engine.setFormantFactor(1.0f,formant_);
    for(auto& ch:input_) std::fill(ch.begin(),ch.end(),0.0f);
    for(auto& ch:output_) std::fill(ch.begin(),ch.end(),0.0f);
}
void PrecisionPitch::process(const float* const* input,float* const* output,int samples,float semitones,bool formant) noexcept {
    if(!impl_ || !input || !output || samples<=0) return;
    for(int c=0;c<channels_;++c) if(!input[c] || !output[c]) return;
    const float target=safePitch(semitones);
    for(int i=0;i<samples;++i) {
        for(int c=0;c<channels_;++c) {
            input_[c][position_]=safeAudioSample(input[c][i]);
            const float sample=output_[c][position_];
            output[c][i]=std::isfinite(sample)?sample:0.0f;
        }
        if(++position_==blockSize) {
            position_=0;
            const float step=PitchSlew::semitonesPerSecond*blockSize/rate_;
            currentPitch_+=std::clamp(target-currentPitch_,-step,step);
            impl_->engine.setTransposeSemitones(currentPitch_);
            if(formant!=formant_) {formant_=formant;impl_->engine.setFormantFactor(1.0f,formant_);}
            impl_->engine.process(inputs_,blockSize,outputs_,blockSize);
        }
    }
}
}
