#include "dsp/PrecisionStereoPitch.h"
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
static std::atomic<int> allocations{0};static thread_local bool tracking=false;
void* operator new(std::size_t n){if(tracking)++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void* p) noexcept{std::free(p);}void operator delete(void* p,std::size_t) noexcept{std::free(p);}
#if defined(HALCYON_WRAP_HEAP)
extern "C" void* __real_malloc(std::size_t);extern "C" void* __real_calloc(std::size_t,std::size_t);extern "C" void* __real_realloc(void*,std::size_t);
extern "C" void* __wrap_malloc(std::size_t n){if(tracking)++allocations;return __real_malloc(n);}
extern "C" void* __wrap_calloc(std::size_t a,std::size_t b){if(tracking)++allocations;return __real_calloc(a,b);}
extern "C" void* __wrap_realloc(void* p,std::size_t n){if(tracking)++allocations;return __real_realloc(p,n);}
#endif
int main(){
 constexpr int rate=48000,n=rate*3;std::vector<float> l(n),r(n),a(n),b(n),x(n),y(n);
 for(int i=0;i<n;++i){l[i]=float(.2*std::sin(i*.029));r[i]=float(.15*std::sin(i*.043));}
 for(bool linked:{false,true}){
  halcyon::PrecisionStereoPitch bank;bank.prepare(rate,2,3,false,linked);
  halcyon::PrecisionPitch refL,refR;refL.prepare(rate,linked?2:1,3,false);if(!linked)refR.prepare(rate,1,3,false);
  for(int pos=0;pos<n;){int count=std::min(137,n-pos);const float* ip[]={l.data()+pos,r.data()+pos};float* op[]={a.data()+pos,b.data()+pos};float* ref[]={x.data()+pos,y.data()+pos};
   tracking=true;bank.process(ip,op,count,3,false,linked);tracking=false;
   if(linked)refL.process(ip,ref,count,3,false);
   else{const float* ip2[]={ip[1]};float* op2[]={ref[1]};refL.process(ip,ref,count,3,false);refR.process(ip2,op2,count,3,false);}
   pos+=count;
  }
  for(int i=0;i<n;++i){assert(std::isfinite(a[i])&&std::isfinite(b[i]));assert(std::abs(a[i]-x[i])<1e-6f&&std::abs(b[i]-y[i])<1e-6f);}
  assert(allocations==0);
  tracking=true;bank.reset(-7,true,linked);tracking=false;assert(allocations==0);
  float zero[257]{},u[257]{},v[257]{};const float* ip[]={zero,zero};float* op[]={u,v};
  for(int j=0;j<300;++j){tracking=true;bank.process(ip,op,257,-7,true,linked);tracking=false;for(int i=0;i<257;++i)assert(std::abs(u[i])<1e-9f&&std::abs(v[i])<1e-9f);}
  assert(allocations==0);
 }
 // Unity signal and latency are exact; no channel cross-talk.
 for(int channels:{1,2}) {
  halcyon::PrecisionStereoPitch bank;bank.prepare(rate,channels,0,false,true);int delay=bank.latencySamples();
  for(int pos=0;pos<n;){int count=std::min(777,n-pos);const float* ip[]={l.data()+pos,r.data()+pos};float* op[]={a.data()+pos,b.data()+pos};bank.process(ip,op,count,0,false,true);pos+=count;}
  for(int i=0;i<n;++i){assert(a[i]==(i<delay?0.f:l[i-delay]));if(channels==2)assert(b[i]==(i<delay?0.f:r[i-delay]));}
 }
 // Identical automation events must yield the same audio independent of
 // the sizes in which the host delivers samples.
 {
  halcyon::PrecisionStereoPitch one,two;one.prepare(rate,2,0,false,true);two.prepare(rate,2,0,false,true);
  auto render=[&](halcyon::PrecisionStereoPitch& bank,std::vector<float>& outL,std::vector<float>& outR,int size){
   for(int pos=0;pos<n;){int boundary=pos<rate?rate:pos<rate*2?rate*2:n;int count=std::min({size,boundary-pos,n-pos});
    const float* ip[]={l.data()+pos,r.data()+pos};float* op[]={outL.data()+pos,outR.data()+pos};float pitch=pos<rate?0.f:pos<rate*2?7.f:0.f;
    tracking=true;bank.process(ip,op,count,pitch,pos>=rate,pos<rate*2);tracking=false;pos+=count;
   }
  };render(one,a,b,64);render(two,x,y,777);
  for(int i=0;i<n;++i){assert(std::isfinite(a[i])&&std::isfinite(b[i]));assert(std::abs(a[i]-x[i])<1e-6f&&std::abs(b[i]-y[i])<1e-6f);}
  for(int i=n-5000;i<n;++i){assert(std::abs(a[i]-l[i-one.latencySamples()])<1e-6f);assert(std::abs(b[i]-r[i-one.latencySamples()])<1e-6f);}
  assert(allocations==0);
 }
}
