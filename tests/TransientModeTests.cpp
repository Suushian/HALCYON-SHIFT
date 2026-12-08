#include "dsp/TransientMode.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <limits>

int main(){
 for(int rate:{44100,48000,88200,96000}) {
  halcyon::TransientMode neutral,soft,punch;
  neutral.prepare(rate,0);soft.prepare(rate,1);punch.prepare(rate,2);
  float minSoft=1, maxPunch=1;
  for(int i=0;i<rate;++i) {
   float input=i<rate/8 ? 0.f : (i<rate/4 ? .2f : .04f);
   float nl=input,nr=-input*.5f,sl=nl,sr=nr,pl=nl,pr=nr;
   neutral.process(nl,nr,2);soft.process(sl,sr,2);punch.process(pl,pr,2);
   assert(nl==input && nr==-input*.5f);
   assert(std::isfinite(sl)&&std::isfinite(sr)&&std::isfinite(pl)&&std::isfinite(pr));
   if(input>0){minSoft=std::min(minSoft,sl/input);maxPunch=std::max(maxPunch,pl/input);assert(std::abs(sr+sl*.5f)<1e-6f);assert(std::abs(pr+pl*.5f)<1e-6f);}
  }
  assert(minSoft<.90f && minSoft>=.649f && maxPunch>1.1f && maxPunch<=1.351f);
  neutral.setMode(2);
  for(int i=0;i<rate/8;++i){float a=.2f,b=0;neutral.process(a,b,1);assert(std::isfinite(a)&&a>=.2f&&a<=.271f);}
  // During rapid mode automation, the bounded smoothed gain cannot jump
  // abruptly between its extremes for a constant finite input.
  halcyon::TransientMode automated; automated.prepare(rate,0); float previousGain=1.f;
  for(int i=0;i<rate/2;++i){
   if(i%101==0) automated.setMode((i/101)%3);
   float l=.25f,r=.125f;automated.process(l,r,2);
   float gain=l/.25f;assert(std::abs(gain-previousGain)<.02f);previousGain=gain;
   assert(std::abs(r-l*.5f)<1e-6f);
  }
  neutral.reset(0);float l=std::numeric_limits<float>::quiet_NaN(),r=std::numeric_limits<float>::infinity();neutral.process(l,r,2);assert(l==0 && r==0);
 }
}
