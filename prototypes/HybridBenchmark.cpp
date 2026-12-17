#include "dsp/HybridPitch.h"
#include "dsp/StereoLinkPitch.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include <type_traits>

template<class Engine> void measure(const char* label,Engine& engine,int rate,bool doSwitch) {
 constexpr int block=128,seconds=4;
 std::vector<float> left(block),right(block),outL(block),outR(block),times;
 times.reserve(rate*seconds/block+1);
 double total=0;int misses=0,index=0;
 for(int pos=0;pos<rate*seconds;pos+=block) {
  int n=std::min(block,rate*seconds-pos);
  for(int i=0;i<n;++i){left[i]=float(.2*std::sin((pos+i)*.027));right[i]=float(.2*std::sin((pos+i)*.041));}
  const float* in[]={left.data(),right.data()};float* out[]={outL.data(),outR.data()};
  auto start=std::chrono::steady_clock::now();
  if constexpr(std::is_same_v<Engine,halcyon::HybridPitch>) engine.process(in,out,n,-7,false,true,doSwitch && pos>=rate);
  else engine.process(in,out,n,-7,false,true);
  const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  total+=elapsed;misses+=elapsed>double(n)/rate;times.push_back(float(elapsed*rate/n));++index;
 }
 std::sort(times.begin(),times.end());
 std::printf("%s,%d,%d,%.4f,%.4f,%.4f,%d,%d,%d\n",label,rate,block,total/seconds,times[size_t(.99*(times.size()-1))],times.back(),misses,index,engine.latencySamples());
}
int main(){
 std::puts("mode,rate,block,avg_realtime,p99_realtime,max_realtime,deadline_misses,callbacks,latency_samples");
 for(int rate:{48000,96000}) {
  halcyon::StereoLinkPitch legacy;legacy.prepare(rate,2,-7,false,true);measure("legacy",legacy,rate,false);
  halcyon::HybridPitch stationary;stationary.prepare(rate,2,-7,false,true,false);measure("hybrid_legacy",stationary,rate,false);
  halcyon::HybridPitch sw;sw.prepare(rate,2,-7,false,true,false);measure("hybrid_switch",sw,rate,true);
 }
}
