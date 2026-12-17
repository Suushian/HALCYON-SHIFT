// Deterministic raw float render for same-platform bitwise before/after checks.
// Binary stdout is intentional; never use it as a WAV file.
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include "dsp/StereoLinkPitch.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
int main() {
#ifdef _WIN32
 _setmode(_fileno(stdout),_O_BINARY);
#endif
 constexpr double pi=3.14159265358979323846;
 for(int rate : {44100,48000,96000}) for(int channels : {1,2}) {
  halcyon::StereoLinkPitch e;e.prepare(rate,channels,3,false,true);
  float l[173],r[173],a[173],b[173];const float* in[]={l,r};float* out[]={a,b};
  for(int pos=0;pos<rate*3;) {
   int seg=pos/(rate/2),edge=(seg+1)*(rate/2);int n=std::min({173,edge-pos,rate*3-pos});
   for(int j=0;j<n;++j){int i=pos+j;l[j]=float(.14*sin(2*pi*217*i/rate)+.03*sin(2*pi*877*i/rate)+((i%7919)<16?.15:0));r[j]=float(.12*sin(2*pi*357*i/rate));}
   e.process(in,out,n,(seg%3==0)?3.f:(seg%3==1)?-7.f:0.f,seg%2==1,seg%2==0);
   fwrite(a,sizeof(float),n,stdout);if(channels==2)fwrite(b,sizeof(float),n,stdout);pos+=n;
  }
 }
}
