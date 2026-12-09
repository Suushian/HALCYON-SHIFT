#include "dsp/StereoLinkPitch.h"
#include "dsp/PrecisionStereoPitch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <cassert>
#include <cmath>

// Hosts can stop processing and reprepare the same plugin with a new layout.
// Test repeated stereo -> mono -> stereo transitions against a fresh bank.
template<class Bank>
void verify() {
 constexpr int rate=48000,block=137;
 Bank reused;
 for(int channels:{2,1,2,1}) {
  reused.prepare(rate,channels,3.f,true,true);
  Bank fresh;fresh.prepare(rate,channels,3.f,true,true);
  assert(reused.latencySamples()==fresh.latencySamples());
  float l[block],r[block],a[block],b[block],x[block],y[block];
  const float* in[]={l,r};float* out[]={a,b};float* ref[]={x,y};
  for(int pos=0;pos<rate*2;pos+=block) {
   int count=std::min(block,rate*2-pos);
   for(int i=0;i<count;++i) {l[i]=float(.15*std::sin((pos+i)*.027));r[i]=float(.12*std::sin((pos+i)*.046));}
   const bool linked=pos<rate;
   const float pitch=pos<rate?3.f:-7.f;
   reused.process(in,out,count,pitch,true,linked);
   fresh.process(in,ref,count,pitch,true,linked);
   for(int i=0;i<count;++i) {
    assert(std::isfinite(a[i]) && std::abs(a[i]-x[i])<1.e-6f);
    if(channels==2)assert(std::isfinite(b[i]) && std::abs(b[i]-y[i])<1.e-6f);
   }
  }
 }
}
int main(){ verify<halcyon::StereoLinkPitch>();verify<halcyon::PrecisionStereoPitch>(); }
