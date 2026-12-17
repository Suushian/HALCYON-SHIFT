#include "StereoLinkPitch.h"
#include "AudioSafety.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace halcyon {
bool StereoLinkPitch::buildApart(int rate, int channels, float pitch, bool formant) {
    auto e = std::make_unique<RealtimePitch>();
    e->prepare(rate, channels, safePitch(pitch), formant, false, false, 256);
    // Constant reported latency is a PDC contract; refuse an engine that would
    // change it rather than mis-align every dry/wet transition.
    if (linkedOwner_ && e->latencySamples() != linkedOwner_->latencySamples()) return false;
    apartOwner_ = std::move(e);
    apartPublished_.store(apartOwner_.get(), std::memory_order_release);
    return true;
}

bool StereoLinkPitch::ensureApartEngine(int rate, int channels, float pitch, bool formant) {
    if (apartOwner_) return true;
    if (channels_ != 2 || channels != 2 || sampleRate_ != rate || !linkedOwner_) return false;
    return buildApart(rate, channels, pitch, formant);
}

void StereoLinkPitch::startVariant(int variant, float pitch, bool formant) noexcept {
    auto* e = engine(variant);
    if (!e) return;
    // Allocation-free after prepare: the engine reuses its own reset scratch,
    // and the alignment ring keeps its capacity.
    e->reset(pitch, formant);
    for (int ch = 0; ch < channels_; ++ch)
        std::fill(alignment_[variant][ch].begin(), alignment_[variant][ch].end(), 0.0f);
    alignWrite_[variant] = 0;
    running_[variant] = true;
    // One full latency of input must pass before this engine's output is
    // time-aligned with the running one and safe to fade in.
    warm_[variant] = latency_ + 1;
}

void StereoLinkPitch::prepare(int rate,int channels,float pitch,bool formant,bool linked) {
    if(rate<8000 || rate>192000 || channels<1 || channels>2) throw std::invalid_argument("unsupported sample rate or channel count");
    pitch=safePitch(pitch);
    channels_=channels; variants_=channels==1 ? 1 : 2; sampleRate_=rate; latency_=0;
    linkedOwner_=std::make_unique<RealtimePitch>();
    linkedOwner_->prepare(rate,channels,pitch,formant,false,true,0);
    linkedPublished_.store(linkedOwner_.get(),std::memory_order_release);
    linkedEngine_=linkedOwner_.get(); // prepare runs with processing stopped
    latency_=linkedOwner_->latencySamples();

    if (channels==2) {
        if (linked) {
            if (apartOwner_) {
                // Already allocated in this instance: keep it at the new rate.
                apartOwner_->prepare(rate,channels,pitch,formant,false,false,256);
                apartPublished_.store(apartOwner_.get(),std::memory_order_release);
                apartEngine_=apartOwner_.get();
                latency_=std::max(latency_,apartOwner_->latencySamples());
            } else {
                apartPublished_.store(nullptr,std::memory_order_release);
                apartEngine_=nullptr;
            }
        } else {
            // A failed build degrades to linked processing instead of throwing
            // across the plug-in ABI; the parameter keeps working once a later
            // prepare or the message-thread poll succeeds.
            if (buildApart(rate,channels,pitch,formant)) {
                apartEngine_=apartOwner_.get();
                latency_=std::max(latency_,apartOwner_->latencySamples());
            } else {
                // A previous engine could not be re-created at this rate; drop
                // it instead of leaving hasApartEngine() true for a pointer
                // the audio thread will never adopt.
                apartPublished_.store(nullptr,std::memory_order_release);
                apartOwner_.reset();
                apartEngine_=nullptr;
            }
        }
        for(int v=0;v<2;++v) {
            const int engineLatency = (v==0 || !apartOwner_) ? linkedOwner_->latencySamples()
                                                             : apartOwner_->latencySamples();
            alignLength_[v]=latency_-engineLatency+1; alignWrite_[v]=0;
            for(int ch=0;ch<channels_;++ch) alignment_[v][ch].assign(alignLength_[v],0.0f);
        }
    } else {
        apartPublished_.store(nullptr,std::memory_order_release);
        apartOwner_.reset();
        apartEngine_=nullptr;
        for (auto& ring : alignment_[1]) std::vector<float>().swap(ring);
        std::vector<float>().swap(alignment_[0][1]);
        std::vector<float>().swap(unityDelay_[1]);
        alignLength_[0]=latency_-linkedOwner_->latencySamples()+1; alignWrite_[0]=0;
        for(int ch=0;ch<channels_;++ch) alignment_[0][ch].assign(alignLength_[0],0.0f);
    }
    unityLength_=latency_+1; unityWrite_=0;
    for(int ch=0;ch<channels_;++ch) unityDelay_[ch].assign(unityLength_,0.0f);
    unityRamp_=std::max(1,int(rate*0.020));
    zeroTarget_=pitch==0.0f;
    unityMix_=zeroTarget_ ? 1.0f : 0.0f; unityWait_=0;
    rampLength_=std::max(1,int(rate*0.03));
    const bool apartReady = apartEngine_ != nullptr;
    apart_=target_=(linked || !apartReady) ? 0.0f : 1.0f;
    step_=0; rampRemaining_=0; rampPending_=false;
    lastPitch_=zeroTarget_ ? 0.0f : pitch;
    // Only the variant that carries output at the initial setting starts
    // warm. The other is started on demand by process().
    running_[0] = !zeroTarget_;
    running_[1] = variants_==2 && !zeroTarget_ && !linked && apartEngine_ != nullptr;
    warm_[0]=warm_[1]=0;
    parkDelay_=std::max(1,int(rate/2)); idle_=0;
}
void StereoLinkPitch::reset(float pitch,bool formant,bool linked) noexcept {
    pitch=safePitch(pitch);
    for(int v=0;v<variants_;++v) {
        if(auto* e=engine(v)) e->reset(pitch,formant);
        for(int ch=0;ch<channels_;++ch) std::fill(alignment_[v][ch].begin(),alignment_[v][ch].end(),0.0f);
        alignWrite_[v]=0;
    }
    for(int ch=0;ch<channels_;++ch) std::fill(unityDelay_[ch].begin(),unityDelay_[ch].end(),0.0f);
    unityWrite_=0; zeroTarget_=pitch==0.0f;
    unityMix_=zeroTarget_ ? 1.0f : 0.0f; unityWait_=0;
    const bool apartReady = apartEngine_ != nullptr;
    apart_=target_=(linked || !apartReady) ? 0.0f : 1.0f;
    step_=0; rampRemaining_=0; rampPending_=false;
    running_[0] = !zeroTarget_;
    running_[1] = variants_==2 && !zeroTarget_ && !linked && apartReady;
    warm_[0]=warm_[1]=0;
    idle_=0;
    lastPitch_=zeroTarget_ ? 0.0f : pitch;
}
unsigned StereoLinkPitch::diagnosticCount() const noexcept {
    unsigned total=0;
    if (linkedOwner_) total+=linkedOwner_->diagnosticCount();
    if (apartOwner_) total+=apartOwner_->diagnosticCount();
    return total;
}
int StereoLinkPitch::activeEngineCount() const noexcept {
    return (running_[0] && linkedEngine_ ? 1 : 0) + (running_[1] && apartEngine_ ? 1 : 0);
}
void StereoLinkPitch::process(const float* const* input,float* const* output,int samples,float pitch,bool formant,bool linked,bool wetNeeded) noexcept {
    if(!variants_ || !input || !output || samples<=0) return;
    for(int ch=0;ch<channels_;++ch) if(!input[ch] || !output[ch]) return;
    // Adopt anything the message thread published since the last callback.
    if(auto* p=linkedPublished_.load(std::memory_order_acquire)) linkedEngine_=p;
    apartEngine_=apartPublished_.load(std::memory_order_acquire);
    if(!linkedEngine_) return;
    pitch=safePitch(pitch);
    const bool wantsZero=pitch==0.0f;
    if(wantsZero != zeroTarget_) {
        zeroTarget_=wantsZero;
        // Let the glide settle, then allow a full latency of history before
        // restoring the transparent zero-pitch path. The settle budget uses
        // the pitch actually left behind, not the +/-13 st worst case.
        unityWait_=wantsZero ? linkedEngine_->returnToZeroSamples(lastPitch_)+latency_ : 0;
    }
    if(!wantsZero) lastPitch_=pitch;
    const bool apartAvailable = apartEngine_ != nullptr;
    const float desired=(linked || !apartAvailable) ? 0.0f : 1.0f;
    if(desired!=target_) { target_=desired; rampPending_=true; rampRemaining_=0; step_=0; }
    // Bypass/Mix=0: keep running for a short while (instant A/B), then park.
    if(wetNeeded) idle_=0;
    else idle_=std::min(parkDelay_+1, idle_+samples);
    const bool allowPark = idle_>parkDelay_;

    for(int start=0;start<samples;) {
        const int count=std::min(chunkSize,samples-start);
        const float* ins[]={input[0]+start, channels_==2 ? input[1]+start : nullptr};

        // Decide once per chunk which engines must consume input. A variant is
        // needed while it carries weight, while a pending crossfade may need
        // it, and whenever the transparent unity path is not fully in effect.
        const bool fullyDry = zeroTarget_ && unityWait_==0 && unityMix_>=1.0f;
        const float weight[2] = { variants_==1 ? 1.0f : 1.0f-apart_, variants_==2 ? apart_ : 0.0f };
        const float targetWeight[2] = { variants_==1 ? 1.0f : 1.0f-target_, variants_==2 ? target_ : 0.0f };
        for(int v=0; v<variants_; ++v) {
            const bool need = (wetNeeded || !allowPark) && !fullyDry && engine(v)
                              && (weight[v]>0.0f || targetWeight[v]>0.0f);
            if(need && !running_[v]) {
                startVariant(v,pitch,formant);
            } else if(!need && running_[v]) {
                running_[v]=false;
                warm_[v]=0;
            }
        }

        for(int v=0; v<variants_; ++v) {
            if(running_[v] && engine(v)) {
                float* outs[]={wet_[v][0].data(),wet_[v][1].data()};
                engine(v)->process(ins,outs,count,pitch,formant);
            } else {
                std::fill(wet_[v][0].begin(),wet_[v][0].begin()+count,0.0f);
                std::fill(wet_[v][1].begin(),wet_[v][1].begin()+count,0.0f);
            }
        }

        for(int i=0;i<count;++i) {
            for(int v=0; v<variants_; ++v)
                if(running_[v] && warm_[v]>0) --warm_[v];

            // A pending link crossfade starts only once its destination has
            // consumed a full latency, so it never fades in stale audio.
            const int targetVariant = target_>0.5f ? 1 : 0;
            if(rampPending_ && engine(targetVariant)
               && (!running_[targetVariant] || warm_[targetVariant]==0)) {
                rampRemaining_=rampLength_; step_=(target_-apart_)/float(rampLength_);
                rampPending_=false;
            }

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
            // Only an engine that carries output weight can break the wet
            // path. A variant warming up for a pending crossfade is silent
            // (weight 0) and must not force the dry fallback, otherwise a
            // Stereo Link switch would drop to dry for a full latency.
            const float weightNow[2] = { variants_==1 ? 1.0f : 1.0f-apart_, variants_==2 ? apart_ : 0.0f };
            bool ready=true;
            for(int v=0; v<variants_; ++v)
                if(running_[v] && warm_[v]>0 && weightNow[v]>0.0f) ready=false;
            // Fall back to the transparent delay whenever the wet path is
            // parked, restarting, or settling to zero pitch.
            const float unityTarget = (!wetNeeded || (zeroTarget_ && unityWait_==0) || !ready) ? 1.0f : 0.0f;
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
