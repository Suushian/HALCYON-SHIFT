#include "dsp/PitchVariants.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

static std::atomic<int> allocations{0};
static thread_local bool tracking = false;
void* operator new(std::size_t n) { if (tracking) ++allocations; if (void* p=std::malloc(n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
#if defined(HALCYON_WRAP_HEAP)
extern "C" void* __real_malloc(std::size_t);
extern "C" void* __real_calloc(std::size_t,std::size_t);
extern "C" void* __real_realloc(void*,std::size_t);
extern "C" void* __wrap_malloc(std::size_t n) { if (tracking) ++allocations; return __real_malloc(n); }
extern "C" void* __wrap_calloc(std::size_t n,std::size_t s) { if (tracking) ++allocations; return __real_calloc(n,s); }
extern "C" void* __wrap_realloc(void* p,std::size_t n) { if (tracking) ++allocations; return __real_realloc(p,n); }
#endif

int main() {
    constexpr int rate=48000, total=rate*2;
    std::vector<float> a(total),b(total),out0(total),out1(total),ref0(total),ref1(total);
    for(int i=0;i<total;++i) {
        a[i]=float(0.19*std::sin(2*3.141592653589793*220*i/rate));
        b[i]=float(0.14*std::sin(2*3.141592653589793*337*i/rate));
    }
    for(bool medium:{false,true}) for(bool linked:{false,true}) {
        halcyon::PitchVariants bank; bank.prepare(rate,2,3,true,medium,linked);
        halcyon::RealtimePitch ref; ref.prepare(rate,2,3,true,medium,linked, (medium ? 1 : 0)*128 + (linked ? 0 : 256));
        const int extra=bank.latencySamples()-ref.latencySamples();
        assert(extra>=0);
        for(int pos=0;pos<total;) {
            int count=std::min(777,total-pos);
            const float* in[]={a.data()+pos,b.data()+pos};
            float* out[]={out0.data()+pos,out1.data()+pos};
            float* rout[]={ref0.data()+pos,ref1.data()+pos};
            tracking=true;
            bank.process(in,out,count,3,true,medium,linked);
            tracking=false;
            ref.process(in,rout,count,3,true);
            pos+=count;
        }
        double energy=0;
        for(int i=extra;i<total;++i) {
            assert(std::isfinite(out0[i]) && std::isfinite(out1[i]));
            assert(std::abs(out0[i]-ref0[i-extra])<1e-6f);
            assert(std::abs(out1[i]-ref1[i-extra])<1e-6f);
            energy+=out0[i]*out0[i];
        }
        assert(energy>1);
        assert(allocations==0);

        // Automation across both dimensions and reset may not allocate.
        for(int step=0;step<100;++step) {
            const int pos=(step*777)%(total-777);
            const float* in[]={a.data()+pos,b.data()+pos};
            float* out[]={out0.data()+pos,out1.data()+pos};
            tracking=true;
            bank.process(in,out,777,step%2 ? -13.f : 13.f,step%2,step%3==0,step%5==0);
            if(step%11==0) bank.reset(step%2 ? -13.f : 13.f,step%2,step%3==0,step%5==0);
            tracking=false;
            for(int i=0;i<777;++i) assert(std::isfinite(out[0][i]) && std::isfinite(out[1][i]));
        }
        assert(allocations==0);
        assert(bank.diagnosticCount()==0);
        bank.reset(3,true,medium,linked);
        std::fill(a.begin(),a.begin()+777,0.0f); std::fill(b.begin(),b.begin()+777,0.0f);
        for(int step=0;step<100;++step) {
            const float* in[]={a.data(),b.data()}; float* out[]={out0.data(),out1.data()};
            bank.process(in,out,777,3,true,medium,linked);
            for(int ch=0;ch<2;++ch) for(int i=0;i<777;++i) assert(std::abs(out[ch][i])<1e-9f);
        }
        for(int i=0;i<777;++i) {
            a[i]=float(0.19*std::sin(2*3.141592653589793*220*i/rate));
            b[i]=float(0.14*std::sin(2*3.141592653589793*337*i/rate));
        }
    }
    // Staggered internal blocks must preserve reported startup alignment at
    // unity, including all four variants and both target rate families.
    for (int sr : {48000,96000}) for (bool medium : {false,true}) for (bool linked : {false,true}) {

        halcyon::PitchVariants bank; bank.prepare(sr,2,0,false,medium,linked);
        const int n=sr, impulseAt=sr/4;
        std::vector<float> input(n), output(n), other(n);
        input[impulseAt]=0.9f;
        for(int pos=0;pos<n;) {
            int count=std::min(137,n-pos);
            const float* in[]={input.data()+pos,input.data()+pos};
            float* out[]={output.data()+pos,other.data()+pos};
            bank.process(in,out,count,0,false,medium,linked); pos+=count;
        }
        const auto peak=std::max_element(output.begin(),output.end(),[](float x,float y){return std::abs(x)<std::abs(y);});
        const int error=int(peak-output.begin())-impulseAt-bank.latencySamples();
        if(std::abs(error)>1) { std::fprintf(stderr,"unity alignment mismatch sr=%d medium=%d linked=%d error=%d\n",sr,medium,linked,error); std::abort(); }
        assert(std::abs(*peak)>0.1f);
    }
    // Repeat variable block automation/reset over target rates. Diagnostics
    // indicate an internal underflow even when output samples remain finite.
    for (int sr : {44100,48000,88200,96000}) {
        halcyon::PitchVariants bank; bank.prepare(sr,2,0,false,false,true);
        constexpr int sizes[]={1,17,64,127,256,512,777,2048};
        std::vector<float> l(2048),r(2048),x(2048),y(2048);
        for(int step=0;step<160;++step) {
            int n=sizes[step%8];
            for(int i=0;i<n;++i) {
                l[i]=float(.2*std::sin(2*3.141592653589793*201*(step*2048+i)/sr));
                r[i]=float(.2*std::sin(2*3.141592653589793*393*(step*2048+i)/sr));
            }
            const float* in[]={l.data(),r.data()}; float* out[]={x.data(),y.data()};
            const float pitch=step%2 ? -13.f : 13.f;
            tracking=true;
            bank.process(in,out,n,pitch,step%2,step%3==0,step%5==0);
            if(step%11==0) bank.reset(pitch,step%2,step%3==0,step%5==0);
            tracking=false;
            for(int i=0;i<n;++i) assert(std::isfinite(x[i]) && std::isfinite(y[i]));
        }
        if (bank.diagnosticCount()) { std::fprintf(stderr,"internal diagnostic sr=%d count=%u\n",sr,bank.diagnosticCount()); std::abort(); }
        assert(allocations==0);
    }
    // Mono link control must not change processing. Variable host block sizes
    // must not change a stream when parameter changes occur at the same time.
    halcyon::PitchVariants one,two;
    one.prepare(rate,1,0,false,false,true); two.prepare(rate,1,0,false,false,false);
    for(int pos=0;pos<total;) {
        const int count=std::min(137,total-pos);
        const float* in[]={a.data()+pos}; float* x[]={out0.data()+pos}; float* y[]={out1.data()+pos};
        one.process(in,x,count,0,false,false,true); two.process(in,y,count,0,false,false,false);
        pos+=count;
    }
    for(int i=0;i<total;++i) assert(std::abs(out0[i]-out1[i])<1e-7f);
    std::puts("PitchVariants regression tests passed");
}
