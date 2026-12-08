#include "dsp/StereoLinkPitch.h"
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
#include <vector>
static std::atomic<int> allocations{0};
static thread_local bool tracking=false;
void* operator new(std::size_t n) { if(tracking) ++allocations; if(void* p=std::malloc(n?n:1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p,std::size_t) noexcept { std::free(p); }
#if defined(HALCYON_WRAP_HEAP)
extern "C" void* __real_malloc(std::size_t);
extern "C" void* __real_calloc(std::size_t,std::size_t);
extern "C" void* __real_realloc(void*,std::size_t);
extern "C" void* __wrap_malloc(std::size_t n) { if(tracking) ++allocations; return __real_malloc(n); }
extern "C" void* __wrap_calloc(std::size_t n,std::size_t s) { if(tracking) ++allocations; return __real_calloc(n,s); }
extern "C" void* __wrap_realloc(void* p,std::size_t n) { if(tracking) ++allocations; return __real_realloc(p,n); }
#endif
int main(){
 constexpr int rate=48000,total=rate*2;std::vector<float> l(total),r(total),a(total),b(total),x(total),y(total),linkedOutput(total);
 for(int i=0;i<total;++i){l[i]=float(.2*std::sin(6.28318530718*220*i/rate));r[i]=float(.16*std::sin(6.28318530718*337*i/rate));}
 for(bool linked:{true,false}){
  halcyon::StereoLinkPitch bank;bank.prepare(rate,2,3,true,linked);
  halcyon::RealtimePitch reference;reference.prepare(rate,2,3,true,false,linked,linked?0:256);
  int extra=bank.latencySamples()-reference.latencySamples();assert(extra>=0);
  for(int pos=0;pos<total;){int n=std::min(777,total-pos);const float* in[]={l.data()+pos,r.data()+pos};float* out[]={a.data()+pos,b.data()+pos};float* ref[]={x.data()+pos,y.data()+pos};tracking=true;bank.process(in,out,n,3,true,linked);tracking=false;reference.process(in,ref,n,3,true);pos+=n;}
  for(int i=extra;i<total;++i){assert(std::isfinite(a[i])&&std::isfinite(b[i]));assert(std::abs(a[i]-x[i-extra])<1e-6f);assert(std::abs(b[i]-y[i-extra])<1e-6f);}
  assert(bank.diagnosticCount()==0 && allocations==0);
  if(linked) linkedOutput=a;
  else { float maxdiff=0;for(int i=rate;i<total;++i)maxdiff=std::max(maxdiff,std::abs(a[i]-linkedOutput[i]));assert(maxdiff>1e-4f); }
  for(int step=0;step<100;++step){int pos=(step*777)%(total-777);const float* in[]={l.data()+pos,r.data()+pos};float* out[]={a.data()+pos,b.data()+pos};float pitch=step%2?-13.f:13.f;tracking=true;bank.process(in,out,777,pitch,step%2,step%3==0);if(step%11==0)bank.reset(pitch,step%2,step%3==0);tracking=false;for(int i=0;i<777;++i)assert(std::isfinite(out[0][i])&&std::isfinite(out[1][i]));}
  assert(bank.diagnosticCount()==0 && allocations==0);
  bank.reset(3,true,linked);std::fill(l.begin(),l.begin()+777,0.f);std::fill(r.begin(),r.begin()+777,0.f);
  for(int step=0;step<100;++step){const float* in[]={l.data(),r.data()};float* out[]={a.data(),b.data()};bank.process(in,out,777,3,true,linked);for(int i=0;i<777;++i)assert(std::abs(a[i])<1e-9f&&std::abs(b[i])<1e-9f);}
  for(int i=0;i<777;++i){l[i]=float(.2*std::sin(6.28318530718*220*i/rate));r[i]=float(.16*std::sin(6.28318530718*337*i/rate));}
 }
 for(int sr:{48000,96000})for(bool linked:{false,true}){
  halcyon::StereoLinkPitch bank;bank.prepare(sr,2,0,false,linked);int n=sr,off=sr/4;std::vector<float> in(n),out(n),right(n);in[off]=.9f;
  for(int pos=0;pos<n;){int count=std::min(137,n-pos);const float* ip[]={in.data()+pos,in.data()+pos};float* op[]={out.data()+pos,right.data()+pos};bank.process(ip,op,count,0,false,linked);pos+=count;}
  auto peak=std::max_element(out.begin(),out.end(),[](float a,float b){return std::abs(a)<std::abs(b);});assert(std::abs(int(peak-out.begin())-off-bank.latencySamples())<=1);assert(std::abs(*peak)>.1f);
 }
 // Link automation must be independent of host block segmentation when
 // parameter events occur at the same sample positions.
 {
  halcyon::StereoLinkPitch aBank,bBank; aBank.prepare(rate,2,3,false,true);bBank.prepare(rate,2,3,false,true);
  auto render=[&](halcyon::StereoLinkPitch& bank,std::vector<float>& left,std::vector<float>& right,int chunk){
   for(int pos=0;pos<total;) {
    const int untilEvent=4096-(pos%4096), n=std::min({chunk,untilEvent,total-pos});
    const float* in[]={l.data()+pos,r.data()+pos};float* out[]={left.data()+pos,right.data()+pos};
    bank.process(in,out,n,3,false,(pos/4096)%2==0);pos+=n;
   }
  };
  render(aBank,a,b,64);render(bBank,x,y,777);
  for(int i=0;i<total;++i){assert(std::abs(a[i]-x[i])<1e-6f);assert(std::abs(b[i]-y[i])<1e-6f);}
  assert(aBank.diagnosticCount()==0&&bBank.diagnosticCount()==0);
 }
 halcyon::StereoLinkPitch one,two;one.prepare(rate,1,0,false,true);two.prepare(rate,1,0,false,false);
 for(int pos=0;pos<total;){int n=std::min(137,total-pos);const float* in[]={l.data()+pos};float* out1[]={a.data()+pos};float* out2[]={b.data()+pos};one.process(in,out1,n,0,false,true);two.process(in,out2,n,0,false,false);pos+=n;}
 for(int i=0;i<total;++i)assert(std::abs(a[i]-b[i])<1e-7f);
 std::puts("stereo link prototype tests passed");
}
