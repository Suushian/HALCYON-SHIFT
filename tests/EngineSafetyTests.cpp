#include "dsp/AudioSafety.h"
#include "dsp/PrecisionStereoPitch.h"
#include "dsp/StereoLinkPitch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <vector>

// Large finite input must be removed on both the spectral and unity paths,
// and must not affect subsequent ordinary audio. Both bank implementations
// should match an explicitly cleaned reference with the same event timing.
template<class Bank>
void testBank(float pitch, bool linked) {
    constexpr int rate=48000, total=rate*2;
    Bank actual, reference;
    actual.prepare(rate,2,pitch,false,linked);
    reference.prepare(rate,2,pitch,false,linked);
    float dirty[2][137]{},clean[2][137]{},out[2][137]{},ref[2][137]{};
    const float* input[]={dirty[0],dirty[1]};
    const float* referenceInput[]={clean[0],clean[1]};
    float* output[]={out[0],out[1]};float* referenceOutput[]={ref[0],ref[1]};
    double recovered=0;
    for (int pos=0;pos<total;) {
        const int n=std::min(137,total-pos);
        for(int ch=0;ch<2;++ch)for(int i=0;i<n;++i) {
            const int t=pos+i;
            float x=float(.2*std::sin(6.283185307179586*(220+ch*110)*t/rate));
            if(t>=rate/2 && t<rate/2+512) x=ch ? -1e30f : 1e30f;
            if(t==rate/2+512) x=std::numeric_limits<float>::quiet_NaN();
            dirty[ch][i]=x;
            clean[ch][i]=halcyon::safeAudioSample(x);
        }
        actual.process(input,output,n,pitch,false,linked);
        reference.process(referenceInput,referenceOutput,n,pitch,false,linked);
        for(int ch=0;ch<2;++ch) for(int i=0;i<n;++i) {
            assert(std::isfinite(out[ch][i]));
            assert(std::abs(out[ch][i]-ref[ch][i])<1e-6f);
            if(pos+i>rate*3/2) recovered+=double(out[ch][i])*out[ch][i];
        }
        pos+=n;
    }
    assert(recovered>1.0);
}
// Invalid automation values are normalized to zero consistently in the
// spectral engine and in the latency-aligned zero-pitch bypass path.
template<class Bank>
void testInvalidPitch(float invalid) {
    constexpr int rate=48000, total=rate*3;
    Bank actual, reference;
    actual.prepare(rate,2,7,false,true);
    reference.prepare(rate,2,7,false,true);
    float in[2][137]{},out[2][137]{},ref[2][137]{};
    const float* ip[]={in[0],in[1]};float* op[]={out[0],out[1]};float* rp[]={ref[0],ref[1]};
    for(int pos=0;pos<total;) {
        int n=std::min({137,total-pos,pos<rate ? rate-pos : total-pos});
        for(int ch=0;ch<2;++ch)for(int i=0;i<n;++i)
            in[ch][i]=float(.18*std::sin(6.283185307179586*(220+110*ch)*(pos+i)/rate));
        actual.process(ip,op,n,pos<rate?7.f:invalid,false,true);
        reference.process(ip,rp,n,pos<rate?7.f:0.f,false,true);
        for(int ch=0;ch<2;++ch)for(int i=0;i<n;++i)
            assert(std::abs(out[ch][i]-ref[ch][i])<1e-6f);
        pos+=n;
    }
    actual.reset(invalid,false,true);reference.reset(0,false,true);
    actual.process(ip,op,137,invalid,false,true);reference.process(ip,rp,137,0,false,true);
    for(int ch=0;ch<2;++ch)for(int i=0;i<137;++i) assert(out[ch][i]==ref[ch][i]);
}
int main() {
    using halcyon::safeAudioSample;
    assert(safeAudioSample(0)==0);
    assert(safeAudioSample(-16)==-16); // Floating-point headroom is preserved.
    assert(safeAudioSample(65536)==65536);
    assert(safeAudioSample(std::nextafter(65536.f, std::numeric_limits<float>::infinity()))==0);
    assert(safeAudioSample(-1e30f)==0);
    assert(safeAudioSample(std::numeric_limits<float>::quiet_NaN())==0);
    assert(safeAudioSample(std::numeric_limits<float>::infinity())==0);
    for(float invalid : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()}) {
        testInvalidPitch<halcyon::PrecisionStereoPitch>(invalid);
        testInvalidPitch<halcyon::StereoLinkPitch>(invalid);
    }
    for (float pitch : {0.f,7.f}) for (bool linked : {false,true}) {
        testBank<halcyon::PrecisionStereoPitch>(pitch,linked);
        testBank<halcyon::StereoLinkPitch>(pitch,linked);
    }
}
