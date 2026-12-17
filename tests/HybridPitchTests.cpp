#include "dsp/HybridPitch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <new>
#include <vector>

static thread_local bool tracking=false;
static std::atomic<int> allocations{0};
void* operator new(std::size_t n) { if(tracking)++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc(); }
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
#if defined(HALCYON_WRAP_HEAP)
extern "C" void* __real_malloc(std::size_t);extern "C" void* __real_calloc(std::size_t,std::size_t);extern "C" void* __real_realloc(void*,std::size_t);
extern "C" void* __wrap_malloc(std::size_t n){if(tracking)++allocations;return __real_malloc(n);}
extern "C" void* __wrap_calloc(std::size_t n,std::size_t s){if(tracking)++allocations;return __real_calloc(n,s);}
extern "C" void* __wrap_realloc(void* p,std::size_t n){if(tracking)++allocations;return __real_realloc(p,n);}
#endif

int main() {
 constexpr int rate=48000,n=rate*4;
 std::vector<float> l(n),r(n),a(n),b(n),x(n),y(n);
 for(int i=0;i<n;++i) {l[i]=float(.16*std::sin(i*.031)+.05*std::sin(i*.089));r[i]=float(.13*std::sin(i*.047));}
 // The selected bank in steady state must be exactly that engine with an
 // additional fixed delay, including zero pitch and both stereo link modes.
 for(int channels:{1,2}) for(bool precision:{false,true}) for(float pitch:{0.f,7.f}) {
  halcyon::HybridPitch hybrid;hybrid.prepare(rate,channels,pitch,false,true,precision);
  halcyon::StereoLinkPitch rubber;halcyon::PrecisionStereoPitch fine;
  if(precision) fine.prepare(rate,channels,pitch,false,true);else rubber.prepare(rate,channels,pitch,false,true);
  int delay=hybrid.latencySamples()-(precision?fine.latencySamples():rubber.latencySamples());assert(delay>=0);
  for(int pos=0;pos<n;) {
   int count=std::min(137,n-pos);const float* ip[]={l.data()+pos,r.data()+pos};float* op[]={a.data()+pos,b.data()+pos};float* ref[]={x.data()+pos,y.data()+pos};
   tracking=true;hybrid.process(ip,op,count,pitch,false,true,precision);tracking=false;
   if(precision)fine.process(ip,ref,count,pitch,false,true);else rubber.process(ip,ref,count,pitch,false,true);
   pos+=count;
  }
  for(int i=0;i<n;++i)for(int ch=0;ch<channels;++ch) {
   const float got=ch?b[i]:a[i];const float ref=i<delay?0.f:(ch?y[i-delay]:x[i-delay]);
   assert(std::isfinite(got));assert(std::abs(got-ref)<1.e-6f);
  }
  assert(allocations==0);
  tracking=true;hybrid.reset(pitch,true,false,precision);tracking=false;assert(allocations==0);
 }
 // Identical sample-positioned quality, formant and link automation should
 // not depend on the host's callback size, including reversal during warmup.
 {
  halcyon::HybridPitch one,two;one.prepare(rate,2,3,false,true,false);two.prepare(rate,2,3,false,true,false);
  constexpr int boundaries[]={0,24000,36000,48000,96000,120000,192000};
  auto run=[&](halcyon::HybridPitch& e,std::vector<float>& left,std::vector<float>& right,int block) {
   int segment=0;
   for(int pos=0;pos<n;) {
    while(segment<5 && pos>=boundaries[segment+1])++segment;
    int count=std::min({block,boundaries[segment+1]-pos,n-pos});
    bool quality=(segment==1 || segment>=3);bool link=(segment%2==0);bool formant=(segment>=4);
    const float* ip[]={l.data()+pos,r.data()+pos};float* op[]={left.data()+pos,right.data()+pos};
    tracking=true;e.process(ip,op,count,3,formant,link,quality);tracking=false;pos+=count;
   }
  };
  run(one,a,b,64);run(two,x,y,777);
  for(int i=0;i<n;++i){assert(std::isfinite(a[i])&&std::isfinite(b[i]));assert(std::abs(a[i]-x[i])<1.e-6f);assert(std::abs(b[i]-y[i])<1.e-6f);}
  assert(allocations==0);assert(one.diagnosticCount()==0 && two.diagnosticCount()==0);
 }
 // At unity, the two aligned transparent paths should remain sample-exact
 // during warmup and crossfade, in both switch directions.
 {
  halcyon::HybridPitch switched,reference;switched.prepare(rate,2,0,false,true,false);reference.prepare(rate,2,0,false,true,false);
  for(int pos=0;pos<n;) {
   int edge=pos<rate?rate:pos<rate*3?rate*3:n;int count=std::min({113,edge-pos,n-pos});
   const float* ip[]={l.data()+pos,r.data()+pos};float* oa[]={a.data()+pos,b.data()+pos};float* ob[]={x.data()+pos,y.data()+pos};
   switched.process(ip,oa,count,0,false,true,pos>=rate && pos<rate*3);
   reference.process(ip,ob,count,0,false,true,false);pos+=count;
  }
  for(int i=0;i<n;++i){assert(std::abs(a[i]-x[i])<1.e-6f);assert(std::abs(b[i]-y[i])<1.e-6f);}
 }
 // Cancel a quality request during warmup: output must remain identical to a
 // continuously running legacy instance, without an audible partial switch.
 {
  halcyon::HybridPitch aBank,bBank;aBank.prepare(rate,1,7,false,true,false);bBank.prepare(rate,1,7,false,true,false);
  for(int pos=0;pos<n;) {
   int edge=pos<rate?rate:pos<rate+5000?rate+5000:n;int count=std::min({137,edge-pos,n-pos});
   const float* ip[]={l.data()+pos};float* oa[]={a.data()+pos};float* ob[]={b.data()+pos};
   aBank.process(ip,oa,count,7,false,true,pos>=rate && pos<rate+5000);
   bBank.process(ip,ob,count,7,false,true,false);pos+=count;
  }
  for(int i=0;i<n;++i)assert(std::abs(a[i]-b[i])<1.e-6f);
 }
}
