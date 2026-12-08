#include "dsp/RealtimePitch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <vector>
#include <limits>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <new>
#include <cstdio>

static std::atomic<int> allocations{0};
static bool trackAllocations = false;
void* operator new(std::size_t size) {
    if (trackAllocations) ++allocations;
    if (auto* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using halcyon::RealtimePitch;
int main() {
    constexpr int rate=48000, n=rate*3;
    std::vector<float> left(n), right(n), outputA(n), outputB(n), other(n);
    for(int i=0; i<n; ++i) left[i]=right[i]=0.2f*float(std::sin(2.0*3.141592653589793*220.0*i/rate));
    RealtimePitch a, b;
    a.prepare(rate,2,3.0f,false); b.prepare(rate,2,3.0f,false);
    assert(a.latencySamples()>a.engineBlockSize());
    auto process = [&](RealtimePitch& engine, std::vector<float>& output, bool varying) {
        int pos=0;
        while(pos<n) {
            int count=std::min(varying ? 1+(pos*17%753) : 256,n-pos);
            const float* in[]={left.data()+pos,right.data()+pos};
            float* out[]={output.data()+pos,other.data()+pos};
            engine.process(in,out,count,3,false);
            pos+=count;
        }
    };
    process(a,outputA,false); process(b,outputB,true);
    double energy=0, difference=0;
    for(int i=0;i<n;++i) {
        assert(std::isfinite(outputA[i]) && std::isfinite(outputB[i]));
        difference=std::max(difference,std::abs(double(outputA[i]-outputB[i])));
        if(i>rate*2) energy+=outputA[i]*outputA[i];
    }
    assert(difference<1e-5 && energy>1);
    // Silence/invalid data, fast parameter changes and formant toggles stay finite.
    RealtimePitch c; c.prepare(44100,1);
    float in[17]{}, out[17]{}; in[0]=std::numeric_limits<float>::quiet_NaN();
    const float* ip[]={in}; float* op[]={out};
    trackAllocations = true;
    for(int i=0;i<1500;++i) {
        c.process(ip,op,17,((i/64)%2)?-13.f:13.f,((i/64)%2)==0);
        for(float value:out) assert(std::isfinite(value));
    }
    trackAllocations = false;
    assert(allocations == 0); // operator new only, not a general malloc/lock audit
    c.process(nullptr,nullptr,0,0,false);
    // Reinitialization clears stream history and changes channel layout safely.
    c.prepare(96000,1,-7,true);
    assert(c.latencySamples()>0);
    // At unity, the strongest impulse peak should agree with the reported
    // delay even when host callbacks have a non-engine-sized block.
    for (int sr : {44100,48000,88200,96000}) {
        RealtimePitch impulse; impulse.prepare(sr,1);
        const int offset=sr/4, length=sr;
        std::vector<float> input(length), output(length);
        input[offset]=0.9f;
        for (int pos=0;pos<length;) {
            int count=std::min(137,length-pos);
            const float* ips[]={input.data()+pos}; float* ops[]={output.data()+pos};
            impulse.process(ips,ops,count,0,false); pos+=count;
        }
        const auto it=std::max_element(output.begin(),output.end(),[](float x,float y){return std::abs(x)<std::abs(y);});
        assert(std::abs(int(it-output.begin())-offset-impulse.latencySamples())<=1);
    }
}
