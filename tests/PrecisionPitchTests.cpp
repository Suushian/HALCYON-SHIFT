#include "dsp/PrecisionPitch.h"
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
static thread_local bool tracking=false;
static std::atomic<int> allocations{0};
void* operator new(std::size_t n) { if(tracking) ++allocations; if(auto* p=std::malloc(n?n:1)) return p;throw std::bad_alloc(); }
void operator delete(void* p) noexcept {std::free(p);} void operator delete(void* p,std::size_t) noexcept {std::free(p);}
#if defined(HALCYON_WRAP_HEAP)
extern "C" void* __real_malloc(std::size_t); extern "C" void* __real_calloc(std::size_t,std::size_t); extern "C" void* __real_realloc(void*,std::size_t);
extern "C" void* __wrap_malloc(std::size_t n){if(tracking)++allocations;return __real_malloc(n);}
extern "C" void* __wrap_calloc(std::size_t a,std::size_t b){if(tracking)++allocations;return __real_calloc(a,b);}
extern "C" void* __wrap_realloc(void* p,std::size_t n){if(tracking)++allocations;return __real_realloc(p,n);}
#endif
constexpr double pi=3.14159265358979323846;
int main() {
 for(int rate:{44100,48000,96000}) for(float pitch:{-12.f,-7.f,3.f,7.f,12.f}) for(float frequency:{110.f,220.f}) {
  const int n=rate*3;std::vector<float> input(n),output(n),right(n);
  for(int i=0;i<n;++i)input[i]=float(.2*std::sin(2*pi*frequency*i/rate));
  halcyon::PrecisionPitch engine;engine.prepare(rate,2,pitch,false);
  for(int pos=0;pos<n;) {
   int count=std::min(137,n-pos);const float* ip[]={input.data()+pos,input.data()+pos};float* op[]={output.data()+pos,right.data()+pos};
   tracking=true;engine.process(ip,op,count,pitch,false);tracking=false;pos+=count;
  }
  assert(allocations==0);
  for(int i=2*rate;i<n;++i) {assert(std::isfinite(output[i]));assert(std::abs(output[i]-right[i])<5e-5f);}
  const double expected=frequency*std::pow(2.0,pitch/12);
  auto power=[&](double hz){double re=0,im=0;for(int i=0;i<rate;++i){double w=.5-.5*std::cos(2*pi*i/(rate-1));double phase=2*pi*hz*i/rate;re+=output[2*rate+i]*w*std::cos(phase);im+=output[2*rate+i]*w*std::sin(phase);}return std::hypot(re,im);};
  constexpr double step=.5;double peak=0,at=expected-5;
  for(double f=expected-5;f<=expected+5;f+=step){double p=power(f);if(p>peak){peak=p;at=f;}}
  double a=std::log(power(at-step)+1e-30),b=std::log(peak+1e-30),c=std::log(power(at+step)+1e-30);
  double offset=.5*(a-c)/(a-2*b+c);double hz=at+step*std::clamp(offset,-1.0,1.0);
  double error=1200*std::log2(hz/expected);
  std::printf("rate=%d pitch=%g source=%g error=%g cents latency=%d\n",rate,pitch,frequency,error,engine.latencySamples());std::fflush(stdout);
  assert(std::abs(error)<10);
  tracking=true;engine.reset(pitch,true);tracking=false;assert(allocations==0);
  float zeros[257]{},l[257]{},r[257]{};const float* ip[]={zeros,zeros};float* op[]={l,r};
  for(int i=0;i<200;++i){tracking=true;engine.process(ip,op,257,pitch,true);tracking=false;for(int k=0;k<257;++k)assert(std::abs(l[k])<1e-9f&&std::abs(r[k])<1e-9f);}
  assert(allocations==0);
 }
 // Formant preservation must change nonzero-pitch harmonic output.
 { const int rate=48000,n=rate*3;std::vector<float> in(n),a(n),b(n);
   for(int i=0;i<n;++i)in[i]=float(.12*std::sin(2*pi*110*i/rate)+.08*std::sin(2*pi*220*i/rate)+.06*std::sin(2*pi*440*i/rate)+.04*std::sin(2*pi*880*i/rate));
   halcyon::PrecisionPitch off,on;off.prepare(rate,1,7,false);on.prepare(rate,1,7,true);
   for(int pos=0;pos<n;){int count=std::min(137,n-pos);const float* ip[]={in.data()+pos};float* op0[]={a.data()+pos};float* op1[]={b.data()+pos};
    off.process(ip,op0,count,7,false);on.process(ip,op1,count,7,true);pos+=count;}
   double difference=0;for(int i=2*rate;i<n;++i)difference=std::max(difference,std::abs(double(a[i]-b[i])));
   assert(difference>1e-4);
 }
 // Parameter automation, formant processing and resets on nonzero stereo
 // audio, with heap interception enabled on supported Linux builds.
 { const int rate=48000;halcyon::PrecisionPitch engine;engine.prepare(rate,2,0,false);
   float left[257],right[257],outL[257],outR[257];const float* ip[]={left,right};float* op[]={outL,outR};
   for(int step=0;step<800;++step) {
    for(int i=0;i<257;++i){left[i]=float(.2*std::sin((step*257+i)*.029));right[i]=float(.17*std::sin((step*257+i)*.041));}
    float p=step%2?12.f:-12.f;bool formant=step%3==0;
    tracking=true;engine.process(ip,op,257,p,formant);if(step%73==0)engine.reset(p,formant);tracking=false;
    for(int i=0;i<257;++i)assert(std::isfinite(outL[i])&&std::isfinite(outR[i]));
   }
   assert(allocations==0);
 }
 // Extreme but finite host samples must not poison the spectral state. The
 // reference replaces these pathological samples with silence explicitly.
 // Compare steady playback and subsequent recovery against that reference.
 for (int channels : {1,2}) {
  const int rate=48000,n=rate*3;
  halcyon::PrecisionPitch actual,reference;
  actual.prepare(rate,channels,7,false); reference.prepare(rate,channels,7,false);
  float in[2][257]{},clean[2][257]{},out[2][257]{},expected[2][257]{};
  const float* inputs[]={in[0],in[1]};const float* refs[]={clean[0],clean[1]};
  float* outputs[]={out[0],out[1]};float* refOutputs[]={expected[0],expected[1]};
  double energy=0;
  for(int pos=0;pos<n;) {
   const int count=std::min(257,n-pos);
   for(int ch=0;ch<channels;++ch) for(int i=0;i<count;++i) {
    clean[ch][i]=float(.2*std::sin(2*pi*(220+ch*110)*(pos+i)/rate));
    in[ch][i]=clean[ch][i];
    if(pos+i>=rate/2 && pos+i<rate/2+512) { in[ch][i]=ch? -1e30f : 1e30f; clean[ch][i]=0.f; }
   }
   tracking=true; actual.process(inputs,outputs,count,7,false); tracking=false;
   reference.process(refs,refOutputs,count,7,false);
   for(int ch=0;ch<channels;++ch) for(int i=0;i<count;++i) {
    assert(std::isfinite(out[ch][i]));
    assert(std::abs(out[ch][i]-expected[ch][i])<1e-6f);
    if(pos+i>rate*2) energy+=double(out[ch][i])*out[ch][i];
   }
   pos+=count;
  }
  assert(energy>1);assert(allocations==0);
 }

}
