#include "StereoLinkPitch.h"
#include "AudioSafety.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace halcyon {
void StereoLinkPitch::prepare(int rate,int channels,float pitch,bool formant,bool linked) {
    if(rate<8000 || rate>192000 || channels<1 || channels>2) throw std::invalid_argument("unsupported sample rate or channel count");
    pitch=safePitch(pitch);
    channels_=channels; variants_=channels==1 ? 1 : 2; latency_=0;
    if (channels==1) {
        engines_[1].release();
        for (auto& ring : alignment_[1]) std::vector<float>().swap(ring);
        std::vector<float>().swap(alignment_[0][1]);
        std::vector<float>().swap(unityDelay_[1]);
    }
    for(int v=0;v<variants_;++v) {
        engines_[v].prepare(rate,channels,pitch,formant,false,v==0,v*256);
        latency_=std::max(latency_,engines_[v].latencySamples());
    }
    for(int v=0;v<variants_;++v) {
        alignLength_[v]=latency_-engines_[v].latencySamples()+1; alignWrite_[v]=0;
        for(int ch=0;ch<channels_;++ch) alignment_[v][ch].assign(alignLength_[v],0.0f);
    }
    unityLength_=latency_+1; unityWrite_=0;
    for(int ch=0;ch<channels_;++ch) unityDelay_[ch].assign(unityLength_,0.0f);
    unityRamp_=std::max(1,int(rate*0.020));
    zeroTarget_=pitch==0.0f;
    unityMix_=zeroTarget_ ? 1.0f : 0.0f; unityWait_=0;
    rampLength_=std::max(1,int(rate*0.03));
    apart_=target_=linked ? 0.0f : 1.0f; step_=0; rampRemaining_=0;
}
void StereoLinkPitch::reset(float pitch,bool formant,bool linked) noexcept {
    pitch=safePitch(pitch);
    for(int v=0;v<variants_;++v) {
        engines_[v].reset(pitch,formant);
        for(int ch=0;ch<channels_;++ch) std::fill(alignment_[v][ch].begin(),alignment_[v][ch].end(),0.0f);
        alignWrite_[v]=0;
    }
    for(int ch=0;ch<channels_;++ch) std::fill(unityDelay_[ch].begin(),unityDelay_[ch].end(),0.0f);
    unityWrite_=0; zeroTarget_=pitch==0.0f;
    unityMix_=zeroTarget_ ? 1.0f : 0.0f; unityWait_=0;
    apart_=target_=linked ? 0.0f : 1.0f; step_=0; rampRemaining_=0;
}
void StereoLinkPitch::process(const float* const* input,float* const* output,int samples,float pitch,bool formant,bool linked) noexcept {
    if(!variants_ || !input || !output || samples<=0) return;
    for(int ch=0;ch<channels_;++ch) if(!input[ch] || !output[ch]) return;
    pitch=safePitch(pitch);
    const bool wantsZero=pitch==0.0f;
    if(wantsZero != zeroTarget_) {
        zeroTarget_=wantsZero;
        // Let the pitch glide settle, then allow a full latency of history
        // before restoring the transparent zero-pitch path.
        unityWait_=wantsZero ? engines_[0].maxReturnToZeroSamples()+latency_ : 0;
    }
    const float desired=linked ? 0.0f : 1.0f;
    if(desired!=target_) { target_=desired; rampRemaining_=rampLength_; step_=(target_-apart_)/float(rampLength_); }
    for(int start=0;start<samples;) {
        const int count=std::min(chunkSize,samples-start);
        const float* ins[]={input[0]+start, channels_==2 ? input[1]+start : nullptr};
        for(int v=0;v<variants_;++v) {
            float* outs[]={wet_[v][0].data(),wet_[v][1].data()};
            engines_[v].process(ins,outs,count,pitch,formant);
        }
        for(int i=0;i<count;++i) {
            if(rampRemaining_ && --rampRemaining_==0) apart_=target_;
            else if(rampRemaining_) apart_+=step_;
            float aligned[2][2]{};
            for(int v=0;v<variants_;++v) {
                const int next=alignWrite_[v]+1;
                const int read=next==alignLength_[v] ? 0 : next;
                for(int ch=0;ch<channels_;++ch) {
                    auto& ring=alignment_[v][ch];
                    ring[alignWrite_[v]]=wet_[v][ch][i];
                    aligned[v][ch]=ring[read];
                }
                alignWrite_[v]=read;
            }
            if(zeroTarget_ && unityWait_>0) --unityWait_;
            const float unityTarget=zeroTarget_ && unityWait_==0 ? 1.0f : 0.0f;
            unityMix_ += std::clamp(unityTarget-unityMix_, -1.0f/unityRamp_, 1.0f/unityRamp_);
            const int nextUnity=unityWrite_+1;
            const int unityRead=nextUnity==unityLength_ ? 0 : nextUnity;
            for(int ch=0;ch<channels_;++ch) {
                const float sample=input[ch][start+i];
                unityDelay_[ch][unityWrite_]=safeAudioSample(sample);
                const float processed=variants_==1 ? aligned[0][ch] : aligned[0][ch]*(1.0f-apart_)+aligned[1][ch]*apart_;
                output[ch][start+i]=processed*(1.0f-unityMix_)+unityDelay_[ch][unityRead]*unityMix_;
            }
            unityWrite_=unityRead;
        }
        start+=count;
    }
}
}
