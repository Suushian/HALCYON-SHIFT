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
static thread_local bool trackAllocations = false;
void* operator new(std::size_t size) {
    if (trackAllocations) ++allocations;
    if (auto* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

#if defined(HALCYON_WRAP_HEAP)
extern "C" void* __real_malloc(std::size_t);
extern "C" void* __real_calloc(std::size_t, std::size_t);
extern "C" void* __real_realloc(void*, std::size_t);
extern "C" void* __wrap_malloc(std::size_t n) {
    if (trackAllocations) ++allocations;
    return __real_malloc(n);
}
extern "C" void* __wrap_calloc(std::size_t n, std::size_t size) {
    if (trackAllocations) ++allocations;
    return __real_calloc(n,size);
}
extern "C" void* __wrap_realloc(void* p, std::size_t n) {
    if (trackAllocations) ++allocations;
    return __real_realloc(p,n);
}
#endif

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
    assert(allocations == 0); // see platform-specific heap instrumentation below
    c.process(nullptr,nullptr,0,0,false);
    // Regression: reset after partial blocks and accumulated history clears
    // the engine and adapter, including repeated resets before processing.
    for (int sr : {44100,48000,88200,96000}) for (int channels : {1,2}) {
        RealtimePitch dirty; dirty.prepare(sr,channels,3,true);
        constexpr int block=137;
        float input0[block], input1[block], result0[block], result1[block];
        std::fill(input0,input0+block,0.5f); std::fill(input1,input1+block,-0.25f);
        const float* inputs[]={input0,input1}; float* results[]={result0,result1};
        for (int i=0; i<100; ++i) dirty.process(inputs,results,block,3,true);
        allocations=0; trackAllocations=true;
        dirty.reset(-7,false);
        dirty.reset(3,true); // before first post-reset shift
        trackAllocations=false;
        assert(allocations == 0);
        std::fill(input0,input0+block,0); std::fill(input1,input1+block,0);
        for (int i=0; i<200; ++i) {
            trackAllocations=true;
            dirty.process(inputs,results,block,3,true);
            trackAllocations=false;
            for (int ch=0;ch<channels;++ch) for (int k=0;k<block;++k)
                assert(std::abs(results[ch][k]) < 1e-9f);
        }
        assert(allocations == 0);
    }
    // Regression for resampler history after alternating extreme pitch ratios.
    // A reset must silence both active and crossfade states, not only the
    // last ratio's active filter. Use the same variable callback sequence as
    // the host stress test.
    for (int sr : {44100,48000,88200,96000}) for (int channels : {1,2}) {
        RealtimePitch engine; engine.prepare(sr,channels);
        constexpr int sizes[] = {1,17,64,127,256,512,777,2048};
        float input0[2048]{}, input1[2048]{}, result0[2048]{}, result1[2048]{};
        const float* inputs[] = {input0,input1}; float* results[] = {result0,result1};
        int processed = 0;
        for (int step = 0; step < 240; ++step) {
            int count = sizes[step%8];
            for (int i=0;i<count;++i) {
                input0[i] = float(0.3*std::sin(2.0*3.141592653589793*210*(processed+i)/sr));
                input1[i] = float(0.3*std::sin(2.0*3.141592653589793*280*(processed+i)/sr));
            }
            float pitch = (step%24<12 ? -12.f : 12.f) + (step%16<8 ? -1.f : 1.f);
            engine.process(inputs,results,count,pitch,step%2 != 0);
            processed += count;
        }
        std::fill(input0,input0+128,0.3f); std::fill(input1,input1+128,0.3f);
        engine.process(inputs,results,128,13.f,true);
        allocations=0; trackAllocations=true;
        engine.reset(13.f,true);
        trackAllocations=false;
        std::fill(input0,input0+2048,0); std::fill(input1,input1+2048,0);
        for (int block=0;block<100;++block) {
            trackAllocations=true;
            engine.process(inputs,results,128,13.f,true);
            trackAllocations=false;
            for (int ch=0;ch<channels;++ch) for (int i=0;i<128;++i) {
                if (!(std::abs(results[ch][i]) < 1e-9f)) {
                    std::fprintf(stderr,"reset automation residual rate=%d channels=%d block=%d frame=%d value=%g\n",sr,channels,block,i,results[ch][i]);
                    std::abort();
                }
            }
        }
        assert(allocations == 0);
        // Compare a reset engine with a fresh engine on the same new input.
        RealtimePitch fresh; fresh.prepare(sr,channels,13.f,true);
        engine.reset(13.f,true);
        float fresh0[128]{}, fresh1[128]{}; float* freshResults[] = {fresh0,fresh1};
        for (int block=0;block<120;++block) {
            for (int i=0;i<128;++i) {
                input0[i] = float(0.25*std::sin(2.0*3.141592653589793*330*(block*128+i)/sr));
                input1[i] = float(0.2*std::sin(2.0*3.141592653589793*440*(block*128+i)/sr));
            }
            engine.process(inputs,results,128,13.f,true);
            fresh.process(inputs,freshResults,128,13.f,true);
            for (int ch=0;ch<channels;++ch) for (int i=0;i<128;++i)
                assert(std::isfinite(results[ch][i]) && std::abs(results[ch][i]-freshResults[ch][i]) < 1e-5f);
        }
    }
    // Regression for a two-sample Rubber Band output underflow after repeated
    // transport resets interleaved with extreme pitch automation. The engine
    // diagnostic counter catches the fault even if output remains finite.
    for (int sr : {44100,48000,88200,96000}) {
        constexpr int block=2048;
        RealtimePitch engine; engine.prepare(sr,2,3,true);
        std::vector<float> l(block),r(block),x(block),y(block);
        const float* inputs[]={l.data(),r.data()}; float* outputs[]={x.data(),y.data()};
        for(int step=0;step<100;++step) {
            for(int i=0;i<block;++i) {
                l[i]=float(.19*std::sin(2*3.141592653589793*220*(step*block+i)/sr));
                r[i]=float(.14*std::sin(2*3.141592653589793*337*(step*block+i)/sr));
            }
            const float shift=step%2 ? -13.f : 13.f;
            trackAllocations=true;
            engine.process(inputs,outputs,block,shift,step%2 != 0);
            if(step%11==0) engine.reset(shift,step%2 != 0);
            trackAllocations=false;
            for(int i=0;i<block;++i) assert(std::isfinite(x[i]) && std::isfinite(y[i]));
        }
        if(engine.diagnosticCount()) { std::fprintf(stderr,"engine diagnostics rate=%d count=%u\n",sr,engine.diagnosticCount()); std::abort(); }
        assert(allocations==0);
    }
    // Finer than the 25-cent prepare-time latency probe: sweep one-cent
    // increments after streaming starts and check that the engine never
    // reports a delay beyond the adapter's fixed budget. This is coverage,
    // not a proof for all input/automation histories.
    for (int sr : {44100,48000,88200,96000}) {
        RealtimePitch sweep; sweep.prepare(sr,1,-13,false);
        float input[512]{}, output[512]{};
        const float* inputs[]={input}; float* outputs[]={output};
        for (int cent=-1300; cent<=1300; ++cent) {
            const float pitch=float(cent)/100.f;
            sweep.process(inputs,outputs,512,pitch,false);
        }
        if (sweep.diagnosticCount()) {
            std::fprintf(stderr,"latency sweep diagnostics rate=%d count=%u\n",sr,sweep.diagnosticCount());
            std::abort();
        }
    }
    // Impulse residuals for representative pitch extremes must fit the
    // provisional tail allowance (0.5 seconds beyond the fixed latency).
    for (int sr : {48000,96000}) for (float shift : {-13.f,0.f,13.f}) for (bool formant : {false,true}) {
        RealtimePitch impulse; impulse.prepare(sr,1,shift,formant);
        const int offset=sr/4, length=sr*2;
        std::vector<float> input(length), output(length);
        input[offset]=0.9f;
        for (int pos=0;pos<length;) {
            int count=std::min(137,length-pos);
            const float* ips[]={input.data()+pos}; float* ops[]={output.data()+pos};
            impulse.process(ips,ops,count,shift,formant); pos+=count;
        }
        int last=-1;
        for (int i=0;i<length;++i) if (std::abs(output[i])>1e-7f) last=i;
        assert(last>=offset);
        assert(last-offset <= impulse.latencySamples()+sr/2);
    }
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
