#include "dsp/PitchSlew.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <algorithm>
int main() {
 for(int rate:{8000,44100,48000,88200,96000,192000}) for(int block:{128,256,512,1024}) {
  halcyon::PitchSlew slew;slew.prepare(rate,block);
  for(float start:{-13.f,13.f}) {
   float pitch=start;int blocks=0;
   while(pitch!=0 && blocks<10000) {float next=slew.advance(pitch,0);assert(std::abs(next-pitch)<=slew.step()+1e-6f);pitch=next;++blocks;}
   assert(pitch==0);assert(blocks*block<=slew.maxReturnToZeroSamples());
   double seconds=double(blocks*block)/rate;
   const double ideal=13.0/halcyon::PitchSlew::semitonesPerSecond;
   assert(seconds>=ideal-1e-4 && seconds<=ideal+double(block)/rate+1e-4);
  }
  float pitch=-13;int blocks=0;
  while(pitch!=13 && blocks<10000) {pitch=slew.advance(pitch,13);++blocks;}
  assert(pitch==13);
  const double duration=double(blocks*block)/rate;
  assert(duration>=26.0/halcyon::PitchSlew::semitonesPerSecond-1e-4);
  assert(duration<=26.0/halcyon::PitchSlew::semitonesPerSecond+double(block)/rate+1e-4);
 }
}
