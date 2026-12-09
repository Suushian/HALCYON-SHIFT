#include "HybridPitch.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace halcyon {
void HybridPitch::prepare(int rate,int channels,float pitch,bool formant,bool linked,bool precision) {
    if(rate<8000 || rate>192000 || channels<1 || channels>2) throw std::invalid_argument("unsupported sample rate or channel count");
    channels_=channels;
    legacy_.prepare(rate,channels,pitch,formant,linked);
    precision_.prepare(rate,channels,pitch,formant,linked);
    latency_=std::max(legacy_.latencySamples(),precision_.latencySamples());
    const int delays[]={latency_-legacy_.latencySamples(),latency_-precision_.latencySamples()};
    for(int bank=0;bank<2;++bank) {
        ringLength_[bank]=delays[bank]+1;write_[bank]=0;
        for(int ch=0;ch<channels_;++ch) alignment_[bank][ch].assign(ringLength_[bank],0.f);
    }
    // Processing the incoming bank for longer than its analysis + delay gives
    // it actual recent audio before mixing; this does not prove phase match.
    warmLength_=latency_+int(rate*.25);
    rampLength_=std::max(1,int(rate*.05));
    active_=precision?1:0;blend_=float(active_);warmRemaining_=0;transitioning_=false;
}
void HybridPitch::reset(float pitch,bool formant,bool linked,bool precision) noexcept {
    if(!channels_) return;
    legacy_.reset(pitch,formant,linked);precision_.reset(pitch,formant,linked);
    for(int bank=0;bank<2;++bank) {
        for(int ch=0;ch<channels_;++ch)std::fill(alignment_[bank][ch].begin(),alignment_[bank][ch].end(),0.f);
        write_[bank]=0;
    }
    active_=precision?1:0;blend_=float(active_);warmRemaining_=0;transitioning_=false;
}
void HybridPitch::process(const float* const* input,float* const* output,int samples,float pitch,bool formant,bool linked,bool precision) noexcept {
    if(!channels_ || !input || !output || samples<=0)return;
    for(int ch=0;ch<channels_;++ch)if(!input[ch]||!output[ch])return;
    const int target=precision?1:0;
    if(!transitioning_ && target!=active_) {
        if(target==0) legacy_.reset(pitch,formant,linked); else precision_.reset(pitch,formant,linked);
        warmRemaining_=warmLength_;transitioning_=true;
    } else if(transitioning_ && warmRemaining_>0 && target==active_) {
        // Cancel before the inactive bank becomes audible. A later request
        // starts a fresh prime, so no stale alignment data can leak out.
        transitioning_=false;warmRemaining_=0;
    }
    for(int start=0;start<samples;) {
        int n=std::min(chunk,samples-start);
        if(transitioning_ && warmRemaining_>0)n=std::min(n,warmRemaining_);
        const bool run0=active_==0 || transitioning_,run1=active_==1 || transitioning_;
        const float* ip[]={input[0]+start,channels_==2?input[1]+start:nullptr};
        if(run0) {float* op[]={wet_[0][0].data(),wet_[0][1].data()};legacy_.process(ip,op,n,pitch,formant,linked);}
        if(run1) {float* op[]={wet_[1][0].data(),wet_[1][1].data()};precision_.process(ip,op,n,pitch,formant,linked);}
        for(int i=0;i<n;++i) {
            float aligned[2][2]{};
            for(int bank=0;bank<2;++bank) if(bank==0?run0:run1) {
                const int read=(write_[bank]+1)%ringLength_[bank];
                for(int ch=0;ch<channels_;++ch) {
                    auto& ring=alignment_[bank][ch];ring[write_[bank]]=wet_[bank][ch][i];aligned[bank][ch]=ring[read];
                }
                write_[bank]=read;
            }
            if(transitioning_ && warmRemaining_==0) {
                const float dest=float(target),step=1.f/float(rampLength_);
                blend_+=std::clamp(dest-blend_,-step,step);
                if(std::abs(blend_-dest)<1.e-6f) {blend_=dest;active_=target;transitioning_=false;}
            }
            for(int ch=0;ch<channels_;++ch)
                output[ch][start+i]=aligned[0][ch]*(1.f-blend_)+aligned[1][ch]*blend_;
        }
        if(warmRemaining_>0) warmRemaining_-=n;
        start+=n;
    }
}
}
