#pragma once
#include <algorithm>
#include <cmath>

namespace halcyon {
// Optional wet-only dynamic emphasis; it does not reconstruct transients lost
// inside the pitch engine. One linked detector and gain preserve stereo ratio.
class TransientMode {
public:
    void prepare(double sampleRate, int initialMode) noexcept {
        if (!std::isfinite(sampleRate) || sampleRate < 8000 || sampleRate > 192000) sampleRate = 48000;
        rate_ = sampleRate;
        fastAttack_ = coefficient(.001); fastRelease_ = coefficient(.025);
        slowAttack_ = coefficient(.050); slowRelease_ = coefficient(.150);
        rampLength_ = std::max(1,int(sampleRate*.020));
        reset(initialMode);
    }
    void reset(int mode) noexcept {
        fast_=slow_=0;
        current_=target_=depth(mode);step_=0;remaining_=0;
    }
    void setMode(int mode) noexcept {
        const float value=depth(mode);
        if(value!=target_) { target_=value; remaining_=rampLength_; step_=(target_-current_)/float(rampLength_); }
    }
    void process(float& left, float& right, int channels) noexcept {
        const float l=std::isfinite(left)?left:0.f;
        const float r=channels==2 && std::isfinite(right)?right:0.f;
        const float peak=std::max(std::abs(l),std::abs(r));
        fast_ += (peak-fast_)*(peak>fast_ ? fastAttack_ : fastRelease_);
        slow_ += (peak-slow_)*(peak>slow_ ? slowAttack_ : slowRelease_);
        const float transient=std::clamp((fast_-slow_)/(fast_+0.05f),0.f,1.f);
        if(remaining_ && --remaining_==0) current_=target_;
        else if(remaining_) current_+=step_;
        // Exactly unity in Neutral, even while the detector tracks history.
        const float gain=1.f+current_*transient;
        left=l*gain;
        if(channels==2) right=r*gain;
    }
private:
    double rate_=48000;
    float fast_=0, slow_=0, fastAttack_=0, fastRelease_=0, slowAttack_=0, slowRelease_=0;
    float current_=0,target_=0,step_=0;
    int rampLength_=1,remaining_=0;
    float coefficient(double seconds) const noexcept { return float(1.0-std::exp(-1.0/(rate_*seconds))); }
    // Neutral, Soft, Punch. Bounded gain: [0.65, 1.35].
    static float depth(int mode) noexcept { return mode==1 ? -.35f : mode==2 ? .35f : 0.f; }
};
}
