#include "dsp/RealtimePitch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>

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
 constexpr int block=128;
 for(int rate:{8000,16000,32000,44100,48000,96000}) for(int channels:{1,2}) {
  halcyon::RealtimePitch e;e.prepare(rate,channels,-13,false,false,true);
  float l[block],r[block],a[block],b[block];const float* in[]={l,r};float* out[]={a,b};
  allocations=0;
  for(int pos=0;pos<rate*3;) {
   const int n=std::min(block,rate*3-pos);
   for(int i=0;i<n;++i){l[i]=float(.1*std::sin((pos+i)*.08));r[i]=float(.1*std::sin((pos+i)*.13));}
   float pitch=pos<rate*3/2?13.f:-13.f;
   tracking=true;e.process(in,out,n,pitch,(pos/block)%31<15);tracking=false;
   if(allocations.load()) {std::fprintf(stderr,"allocation rate=%d channels=%d pos=%d count=%d\n",rate,channels,pos,allocations.load());std::abort();}
   for(int i=0;i<n;++i){assert(std::isfinite(a[i]));if(channels==2)assert(std::isfinite(b[i]));}
   pos+=n;
  }
  tracking=true;e.reset(3,true);tracking=false;
  assert(allocations.load()==0);
  assert(e.diagnosticCount()==0);
 }
}
