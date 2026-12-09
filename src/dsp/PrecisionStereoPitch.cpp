#include "PrecisionStereoPitch.h"
#include "AudioSafety.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace halcyon {
void PrecisionStereoPitch::prepare(int rate,int channels,float pitch,bool formant,bool linked) {
    if(rate<8000 || rate>192000 || channels<1 || channels>2) throw std::invalid_argument("unsupported sample rate or channel count");
    pitch=safePitch(pitch);
    channels_=channels;
    if(channels==1) {
        engines_[1].release();engines_[2].release();
        std::vector<float>().swap(unityDelay_[1]);
    }
    engines_[0].prepare(rate,channels,pitch,formant);
    if(channels==2) {
        engines_[1].prepare(rate,1,pitch,formant);engines_[2].prepare(rate,1,pitch,formant);
        if(engines_[1].latencySamples()!=engines_[0].latencySamples() || engines_[2].latencySamples()!=engines_[0].latencySamples())
            throw std::runtime_error("precision engine channel latency mismatch");
    }
    latency_=engines_[0].latencySamples();
    unityLength_=latency_+1;unityWrite_=0;
    for(int ch=0;ch<channels_;++ch) unityDelay_[ch].assign(unityLength_,0.f);
    slew_.prepare(rate,256);
    unityRamp_=std::max(1,int(rate*.02));linkRamp_=std::max(1,int(rate*.03));
    zeroTarget_=pitch==0.f;unityMix_=zeroTarget_?1.f:0.f;wait_=0;
    apart_=target_=linked?0.f:1.f;linkStep_=0;linkRemaining_=0;
}
void PrecisionStereoPitch::reset(float pitch,bool formant,bool linked) noexcept {
    if(!channels_)return;
    pitch=safePitch(pitch);
    engines_[0].reset(pitch,formant);
    if(channels_==2){engines_[1].reset(pitch,formant);engines_[2].reset(pitch,formant);}
    for(int ch=0;ch<channels_;++ch)std::fill(unityDelay_[ch].begin(),unityDelay_[ch].end(),0.f);
    unityWrite_=0;zeroTarget_=pitch==0.f;unityMix_=zeroTarget_?1.f:0.f;wait_=0;
    apart_=target_=linked?0.f:1.f;linkStep_=0;linkRemaining_=0;
}
void PrecisionStereoPitch::process(const float* const* input,float* const* output,int samples,float pitch,bool formant,bool linked) noexcept {
    if(!channels_ || !input || !output || samples<=0)return;
    for(int c=0;c<channels_;++c)if(!input[c]||!output[c])return;
    pitch=safePitch(pitch);
    const bool zero=pitch==0.f;
    if(zero!=zeroTarget_){zeroTarget_=zero;wait_=zero ? slew_.maxReturnToZeroSamples()+latency_:0;}
    const float desired=linked?0.f:1.f;
    if(desired!=target_){target_=desired;linkRemaining_=linkRamp_;linkStep_=(target_-apart_)/float(linkRamp_);}
    for(int start=0;start<samples;) {
        int n=std::min(chunk,samples-start);
        const float* ip[]={input[0]+start,channels_==2?input[1]+start:nullptr};
        float* op[]={wet_[0][0].data(),wet_[0][1].data()};engines_[0].process(ip,op,n,pitch,formant);
        if(channels_==2)for(int ch=0;ch<2;++ch){const float* mi[]={ip[ch]};float* mo[]={wet_[1][ch].data()};engines_[1+ch].process(mi,mo,n,pitch,formant);}
        for(int i=0;i<n;++i) {
            if(linkRemaining_ && --linkRemaining_==0)apart_=target_;else if(linkRemaining_)apart_+=linkStep_;
            if(zeroTarget_&&wait_>0)--wait_;
            float target=zeroTarget_&&wait_==0?1.f:0.f;
            unityMix_+=std::clamp(target-unityMix_,-1.f/unityRamp_,1.f/unityRamp_);
            int read=(unityWrite_+1)%unityLength_;
            for(int ch=0;ch<channels_;++ch){
                const float sample=input[ch][start+i];unityDelay_[ch][unityWrite_]=safeAudioSample(sample);
                float wet=channels_==1?wet_[0][ch][i]:wet_[0][ch][i]*(1.f-apart_)+wet_[1][ch][i]*apart_;
                output[ch][start+i]=wet*(1.f-unityMix_)+unityDelay_[ch][read]*unityMix_;
            }
            unityWrite_=read;
        }
        start+=n;
    }
}
}
