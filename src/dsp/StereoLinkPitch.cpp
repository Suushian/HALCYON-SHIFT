#include "StereoLinkPitch.h"
#include <algorithm>
#include <stdexcept>

namespace halcyon {
void StereoLinkPitch::prepare(int rate,int channels,float pitch,bool formant,bool linked) {
    if(rate<8000 || rate>192000 || channels<1 || channels>2) throw std::invalid_argument("unsupported sample rate or channel count");
    channels_=channels; variants_=channels==1 ? 1 : 2; latency_=0;
    for(int v=0;v<variants_;++v) {
        engines_[v].prepare(rate,channels,pitch,formant,false,v==0,v*256);
        latency_=std::max(latency_,engines_[v].latencySamples());
    }
    for(int v=0;v<variants_;++v) {
        alignLength_[v]=latency_-engines_[v].latencySamples()+1; alignWrite_[v]=0;
        for(int ch=0;ch<channels_;++ch) alignment_[v][ch].assign(alignLength_[v],0.0f);
    }
    rampLength_=std::max(1,int(rate*0.03));
    apart_=target_=linked ? 0.0f : 1.0f; step_=0; rampRemaining_=0;
}
void StereoLinkPitch::reset(float pitch,bool formant,bool linked) noexcept {
    for(int v=0;v<variants_;++v) {
        engines_[v].reset(pitch,formant);
        for(int ch=0;ch<channels_;++ch) std::fill(alignment_[v][ch].begin(),alignment_[v][ch].end(),0.0f);
        alignWrite_[v]=0;
    }
    apart_=target_=linked ? 0.0f : 1.0f; step_=0; rampRemaining_=0;
}
void StereoLinkPitch::process(const float* const* input,float* const* output,int samples,float pitch,bool formant,bool linked) noexcept {
    if(!variants_ || !input || !output || samples<=0) return;
    for(int ch=0;ch<channels_;++ch) if(!input[ch] || !output[ch]) return;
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
                const int read=(alignWrite_[v]+1)%alignLength_[v];
                for(int ch=0;ch<channels_;++ch) {
                    auto& ring=alignment_[v][ch];
                    ring[alignWrite_[v]]=wet_[v][ch][i];
                    aligned[v][ch]=ring[read];
                }
                alignWrite_[v]=read;
            }
            for(int ch=0;ch<channels_;++ch)
                output[ch][start+i] = variants_==1 ? aligned[0][ch] : aligned[0][ch]*(1.0f-apart_)+aligned[1][ch]*apart_;
        }
        start+=count;
    }
}
}
