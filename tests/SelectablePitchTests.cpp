#include "dsp/SelectablePitch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <new>
#include <stdexcept>

static thread_local bool tracking=false;
static std::atomic<int> allocations{0};
void* operator new(std::size_t n) {if(tracking)++allocations;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void* p) noexcept {std::free(p);}
void operator delete(void* p,std::size_t) noexcept {std::free(p);}
#if defined(HALCYON_WRAP_HEAP)
extern "C" void* __real_malloc(std::size_t);extern "C" void* __real_calloc(std::size_t,std::size_t);extern "C" void* __real_realloc(void*,std::size_t);
extern "C" void* __wrap_malloc(std::size_t n){if(tracking)++allocations;return __real_malloc(n);}
extern "C" void* __wrap_calloc(std::size_t n,std::size_t s){if(tracking)++allocations;return __real_calloc(n,s);}
extern "C" void* __wrap_realloc(void* p,std::size_t n){if(tracking)++allocations;return __real_realloc(p,n);}
#endif

int main() {
 using Selection=halcyon::SelectablePitch;
 constexpr int block=137;
 for(int rate:{44100,48000,96000}) for(int channels:{1,2}) {
  Selection e;
  assert(!e.isPrepared() && e.latencySamples()==0);
  // Repeated re-prepare deliberately switches engine and destroys the old one.
  for(auto mode:{Selection::Engine::standard,Selection::Engine::precision,Selection::Engine::standard}) {
   e.prepare(rate,channels,3,false,true,mode);
   halcyon::StereoLinkPitch standard;halcyon::PrecisionStereoPitch precision;
   if(mode==Selection::Engine::standard) standard.prepare(rate,channels,3,false,true);
   else precision.prepare(rate,channels,3,false,true);
   assert(e.isPrepared() && e.engine()==mode);
   assert(e.latencySamples()==(mode==Selection::Engine::standard?standard.latencySamples():precision.latencySamples()));
   float l[block],r[block],a[block],b[block],x[block],y[block];
   const float* in[]={l,r};float* out[]={a,b};float* ref[]={x,y};
   for(int pos=0;pos<rate*2;) {
    int segment=pos/(rate/2);int edge=(segment+1)*(rate/2);
    int n=std::min({block,rate*2-pos,edge-pos});
    for(int i=0;i<n;++i){l[i]=float(.15*std::sin((pos+i)*.03));r[i]=float(.12*std::sin((pos+i)*.045));}
    float pitch=segment==0?3.f:segment==1?-7.f:0.f;
    bool formant=segment%2==1,linked=segment%2==0;
    tracking=true;e.process(in,out,n,pitch,formant,linked);tracking=false;
    if (allocations.load()!=0) {std::fprintf(stderr,"allocation first position=%d segment=%d rate=%d channels=%d engine=%d count=%d\n",pos,segment,rate,channels,int(mode),allocations.load());std::abort();}
    if(mode==Selection::Engine::standard)standard.process(in,ref,n,pitch,formant,linked);
    else precision.process(in,ref,n,pitch,formant,linked);
    for(int i=0;i<n;++i){assert(std::isfinite(a[i]) && a[i]==x[i]);if(channels==2)assert(std::isfinite(b[i]) && b[i]==y[i]);}
    pos+=n;
   }
   if (allocations.load()!=0) {std::fprintf(stderr,"process allocations rate=%d channels=%d engine=%d count=%d\n",rate,channels,int(mode),allocations.load());std::abort();}
   tracking=true;e.reset(3,true,false);tracking=false;
   if (allocations.load()!=0) {std::fprintf(stderr,"reset allocations rate=%d channels=%d engine=%d count=%d\n",rate,channels,int(mode),allocations.load());std::abort();}
   assert(e.diagnosticCount()==0);
   // Invalid new configuration must not replace the existing prepared bank.
   try {e.prepare(0,channels,3,false,true,mode);assert(false);} catch(const std::invalid_argument&) {}
   assert(e.isPrepared() && e.engine()==mode);
  }
  e.release();assert(!e.isPrepared() && e.latencySamples()==0);
 }
}
