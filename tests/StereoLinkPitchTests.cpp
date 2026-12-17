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
static std::atomic<std::size_t> bytes{0};
static thread_local bool tracking=false;
void* operator new(std::size_t n) { if(tracking) ++allocations; bytes.fetch_add(n,std::memory_order_relaxed); if(void* p=std::malloc(n?n:1)) return p; throw std::bad_alloc(); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p,std::size_t) noexcept { std::free(p); }
#if defined(HALCYON_WRAP_HEAP)
extern "C" void* __real_malloc(std::size_t);
extern "C" void* __real_calloc(std::size_t,std::size_t);
extern "C" void* __real_realloc(void*,std::size_t);
extern "C" void* __wrap_malloc(std::size_t n) { if(tracking) ++allocations; bytes.fetch_add(n,std::memory_order_relaxed); return __real_malloc(n); }
extern "C" void* __wrap_calloc(std::size_t n,std::size_t s) { if(tracking) ++allocations; bytes.fetch_add(n*s,std::memory_order_relaxed); return __real_calloc(n,s); }
extern "C" void* __wrap_realloc(void* p,std::size_t n) { if(tracking) ++allocations; bytes.fetch_add(n,std::memory_order_relaxed); return __real_realloc(p,n); }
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
 // Zero pitch is exactly the input delayed by reported latency, including
 // different stereo channels and Formant/Link selection. Reset clears history.
 for(int sr : {44100,48000,88200,96000}) for(int channels : {1,2}) for(bool linked : {false,true}) {
  halcyon::StereoLinkPitch bank;bank.prepare(sr,channels,0,true,linked);
  int length=bank.latencySamples()+10000;std::vector<float> l0(length),r0(length),ol(length),orr(length);
  for(int i=0;i<length;++i) { l0[i]=float(.18*std::sin(i*.091)+.03*std::cos(i*.177));r0[i]=float(.13*std::sin(i*.057)); }
  for(int pos=0;pos<length;) {int n=std::min(137,length-pos);const float* in[]={l0.data()+pos,r0.data()+pos};float* out[]={ol.data()+pos,orr.data()+pos};bank.process(in,out,n,0,true,linked);pos+=n;}
  for(int i=0;i<length;++i) {
   int j=i-bank.latencySamples();assert(ol[i]==(j<0?0.f:l0[j]));if(channels==2)assert(orr[i]==(j<0?0.f:r0[j]));
  }
  bank.reset(0,true,linked);std::fill(l0.begin(),l0.end(),0);std::fill(r0.begin(),r0.end(),0);
  for(int pos=0;pos<length;) {int n=std::min(137,length-pos);const float* in[]={l0.data()+pos,r0.data()+pos};float* out[]={ol.data()+pos,orr.data()+pos};bank.process(in,out,n,0,true,linked);pos+=n;}
  for(int i=0;i<length;++i) {assert(ol[i]==0);if(channels==2)assert(orr[i]==0);}
 }
 // Returning to zero after automation settles to a transparent delay;
 // identical event times yield identical output for different block sizes.
 {
  constexpr int n=rate*3;std::vector<float> input(n),out1(n),out2(n);
  for(int i=0;i<n;++i)input[i]=float(.2*std::sin(i*.031)+.08*std::sin(i*.059));
  halcyon::StereoLinkPitch first,second;first.prepare(rate,1,0,false,true);second.prepare(rate,1,0,false,true);
  auto run=[&](halcyon::StereoLinkPitch& bank,std::vector<float>& out,int size) {
   for(int pos=0;pos<n;) {
    int boundary=pos<rate?rate:pos<2*rate?2*rate:n;
    int count=std::min({size,boundary-pos,n-pos});const float* ip[]={input.data()+pos};float* op[]={out.data()+pos};
    bank.process(ip,op,count,pos<rate?0.f:pos<2*rate?7.f:0.f,false,true);pos+=count;
   }
  };
  run(first,out1,64);run(second,out2,777);
  for(int i=0;i<n;++i) { assert(std::isfinite(out1[i]));assert(std::abs(out1[i]-out2[i])<1e-6f); }
  for(int i=n-10000;i<n;++i) assert(std::abs(out1[i]-input[i-first.latencySamples()])<1e-6f);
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

 // Resource contract: only engines that carry output may run. At unity pitch
 // every shifter is parked, in a settled stereo link state exactly one runs,
 // and a sustained bypass/Mix=0 state parks all of them after a short linger.
 {
  halcyon::StereoLinkPitch bank;bank.prepare(rate,2,0,false,true);
  auto run=[&](float pitch,bool linked,bool wet,int frames,std::vector<float>& out) {
   out.assign(size_t(frames),0.f);
   for(int pos=0;pos<frames;) {
    const int n=std::min(137,frames-pos);const float* in[]={l.data()+pos,r.data()+pos};float* op[]={out.data()+pos,out.data()+pos};
    bank.process(in,op,n,pitch,false,linked,wet);pos+=n;
   }
  };
  std::vector<float> out;
  run(0,true,true,rate,out);assert(bank.activeEngineCount()==0);
  for(float x:out)assert(std::isfinite(x));
  run(3,true,true,rate,out);assert(bank.activeEngineCount()==1);
  for(float x:out)assert(std::isfinite(x));
  run(3,false,true,rate,out);assert(bank.activeEngineCount()==1);
  // Leaving unity must not open a silent hole: the transparent delay covers
  // the engine restart, so short windows stay well above zero.
  {
   std::vector<float> fade;run(0,true,true,rate/2,fade);
   std::vector<float> l0(static_cast<size_t>(rate)),r0(static_cast<size_t>(rate)),o(static_cast<size_t>(rate));
   for(int i=0;i<rate;++i){l0[i]=float(.2*std::sin(6.28318530718*220*i/rate));r0[i]=l0[i];}
   halcyon::StereoLinkPitch fresh;fresh.prepare(rate,2,0,false,true);
   for(int pos=0;pos<rate;) {int n=std::min(137,rate-pos);const float* in[]={l0.data()+pos,r0.data()+pos};float* op[]={o.data()+pos,o.data()+pos};fresh.process(in,op,n,0,false,true,true);pos+=n;}
   for(int pos=0;pos<rate;) {int n=std::min(137,rate-pos);const float* in[]={l0.data()+pos,r0.data()+pos};float* op[]={o.data()+pos,o.data()+pos};fresh.process(in,op,n,7,false,true,true);pos+=n;}
   for(int i=rate/2;i<rate;i+=240) {double sum=0;for(int k=0;k<240;++k)sum+=double(o[i+k])*o[i+k];assert(std::sqrt(sum/240)>0.05);}
  }
  run(3,true,false,rate/4,out);assert(bank.activeEngineCount()==1); // brief mute keeps A/B instant
  run(3,true,false,rate,out);assert(bank.activeEngineCount()==0);   // sustained mute parks
  run(3,true,true,rate,out);assert(bank.activeEngineCount()==1);
 }

 // Lazy allocation: a default (linked) stereo instance must not build the
 // apart engine; enabling Stereo Link later builds it without changing the
 // reported latency.
 {
  const std::size_t before=bytes.load();
  halcyon::StereoLinkPitch bank;bank.prepare(rate,2,3,false,true);
  const std::size_t linkedBytes=bytes.load()-before;
  assert(!bank.hasApartEngine());assert(bank.activeEngineCount()==1);
  std::vector<float> a1(total),b1(total),a2(total),b2(total);
  for(int pos=0;pos<total/2;){int n=std::min(137,total/2-pos);const float* in[]={l.data()+pos,r.data()+pos};float* op[]={a1.data()+pos,b1.data()+pos};bank.process(in,op,n,3,false,true,true);pos+=n;}
  const int latency=bank.latencySamples();
  assert(bank.ensureApartEngine(rate,2,3,false));
  assert(bank.hasApartEngine());
  const std::size_t bothBytes=bytes.load()-before;
  assert(bothBytes>linkedBytes+2000000); // a real second shifter was built
  for(int pos=total/2;pos<total;){int n=std::min(137,total-pos);const float* in[]={l.data()+pos,r.data()+pos};float* op[]={a2.data()+pos,b2.data()+pos};bank.process(in,op,n,3,false,false,true);pos+=n;}
  assert(bank.activeEngineCount()==1);assert(bank.latencySamples()==latency);
  float maxdiff=0;for(int i=rate;i<total;++i){assert(std::isfinite(a2[i]));maxdiff=std::max(maxdiff,std::abs(a2[i]-a1[i]));}
  assert(maxdiff>1e-4f); // apart processing differs from linked
  halcyon::StereoLinkPitch mono;mono.prepare(rate,1,3,false,false);
  assert(!mono.hasApartEngine());assert(!mono.ensureApartEngine(rate,1,3,false));
 }
 // The unity settle budget follows the pitch actually left behind, so a small
 // move parks much sooner than the old +/-13 st worst case.
 {
  auto settle=[&](float from,int framesAtZero){
   halcyon::StereoLinkPitch bank;bank.prepare(rate,2,from,false,true);
   std::vector<float> o(257);
   for(int pos=0;pos<rate/2;){int n=std::min(137,rate/2-pos);const float* in[]={l.data()+pos,r.data()+pos};float* op[]={o.data(),o.data()};bank.process(in,op,n,from,false,true,true);pos+=n;}
   int done=0;
   while(done<framesAtZero){int n=std::min(137,framesAtZero-done);const float* in[]={l.data()+done,r.data()+done};float* op[]={o.data(),o.data()};bank.process(in,op,n,0.f,false,true,true);done+=n;}
   return bank.activeEngineCount();
  };
  assert(settle(1.0f,rate*2/5)==0);   // 0.4 s is enough after a 1 st move
  assert(settle(13.0f,rate*2/5)==1);  // an octave is still gliding
 }

 // A Stereo Link switch must hold the previous mode while the destination
 // engine warms up; the signal may only change once the crossfade starts.
 {
  halcyon::StereoLinkPitch switched,reference;
  switched.prepare(rate,2,3,false,true);reference.prepare(rate,2,3,false,true);
  assert(switched.ensureApartEngine(rate,2,3,false));
  std::vector<float> sl(total),sr(total),rl(total),rr(total);
  for(int pos=0;pos<rate;){int n=std::min(137,rate-pos);const float* in[]={l.data()+pos,r.data()+pos};
   float* a[]={sl.data()+pos,sr.data()+pos};float* b[]={rl.data()+pos,rr.data()+pos};
   switched.process(in,a,n,3,false,true,true);reference.process(in,b,n,3,false,true,true);pos+=n;}
  const int at=rate;
  for(int pos=at;pos<total;){int n=std::min(137,total-pos);const float* in[]={l.data()+pos,r.data()+pos};
   float* a[]={sl.data()+pos,sr.data()+pos};float* b[]={rl.data()+pos,rr.data()+pos};
   switched.process(in,a,n,3,false,false,true);reference.process(in,b,n,3,false,true,true);pos+=n;}
  for(int i=at;i<at+switched.latencySamples();++i) assert(sl[i]==rl[i]&&sr[i]==rr[i]);
  float diff=0;for(int i=at+rate/5;i<total;++i)diff=std::max(diff,std::abs(sl[i]-rl[i]));
  assert(diff>1e-4f); // the modes are actually different once the fade completes
 }
 std::puts("stereo link prototype tests passed");
}
