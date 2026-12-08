#include "dsp/RealtimePitch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>

int main() {
    // Numeric tail checks, not a universal upper bound or a host-render test.
    // The signal ends abruptly; follow it with more than latency + 0.5 s.
    for (int rate : {44100,48000,88200,96000}) for (int channels : {1,2})
    for (float pitch : {-13.f,0.f,13.f}) for (bool formant : {false,true})
    for (int source=0;source<3;++source) {
        halcyon::RealtimePitch engine; engine.prepare(rate,channels,pitch,formant);
        const int start=rate/4, end=start+rate/4;
        const int budget=engine.latencySamples()+rate/2;
        const int length=end+budget+rate/2;
        std::vector<float> l(length),r(length),out0(length),out1(length);
        std::uint32_t rng=42;
        for(int i=start;i<end;++i) {
            rng=rng*1664525u+1013904223u;
            const float noise=float((rng>>8)*(1.0/16777216.0)*2-1);
            const float t=float(i-start)/rate;
            if(source==0) { l[i]=.5f*std::sin(6.28318530718f*220*t); r[i]=.4f*std::sin(6.28318530718f*330*t); }
            else if(source==1) { l[i]=.4f*noise; r[i]=.3f*noise; }
            else { l[i]=.4f*noise*std::exp(-12*t); r[i]=-l[i]*.5f; }
        }
        for(int pos=0;pos<length;) {
            int n=std::min(257,length-pos);
            const float* in[]={l.data()+pos,r.data()+pos}; float* out[]={out0.data()+pos,out1.data()+pos};
            engine.process(in,out,n,pitch,formant); pos+=n;
        }
        float maxAfter=0, peak=0;
        for(int i=0;i<length;++i) {
            for(int ch=0;ch<channels;++ch) {
                const float value=ch==0 ? out0[i] : out1[i];
                if(!std::isfinite(value)) std::abort();
                peak=std::max(peak,std::abs(value));
                if(i>=end+budget) maxAfter=std::max(maxAfter,std::abs(value));
            }
        }
        if(peak<1e-4f || maxAfter>1e-6f || engine.diagnosticCount()) {
            std::fprintf(stderr,"tail check rate=%d channels=%d pitch=%g formant=%d source=%d peak=%g after=%g diagnostics=%u\n",rate,channels,pitch,int(formant),source,peak,maxAfter,engine.diagnosticCount());
            std::abort();
        }
    }
    std::puts("synthetic tail tests passed");
}
