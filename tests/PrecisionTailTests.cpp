#include "dsp/PrecisionStereoPitch.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>
int main() {
 for(int rate:{44100,48000,96000}) for(int channels:{1,2}) for(float pitch:{-13.f,0.f,13.f}) for(bool formant:{false,true}) {
  halcyon::PrecisionStereoPitch bank;bank.prepare(rate,channels,pitch,formant,true);
  int start=rate/4,end=start+rate/4,budget=bank.latencySamples()+rate/2,n=end+budget+rate/4;
  std::vector<float> l(n),r(n),a(n),b(n);std::uint32_t random=42;
  for(int i=start;i<end;++i){random=random*1664525u+1013904223u;float noise=float((random>>8)*(1.0/16777216.0)*2-1);l[i]=.3f*noise;r[i]=-.15f*noise;}
  for(int pos=0;pos<n;){int count=std::min(257,n-pos);const float* ip[]={l.data()+pos,r.data()+pos};float* op[]={a.data()+pos,b.data()+pos};bank.process(ip,op,count,pitch,formant,true);pos+=count;}
  float peak=0,after=0;for(int i=0;i<n;++i){assert(std::isfinite(a[i])&&std::isfinite(b[i]));peak=std::max(peak,std::abs(a[i]));if(i>=end+budget)after=std::max(after,std::max(std::abs(a[i]),std::abs(b[i])));}
  assert(peak>1e-4f && after<1e-6f);
 }
}
