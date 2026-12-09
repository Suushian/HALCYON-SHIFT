// Exploratory wall-clock benchmark; not a real-time or host guarantee.
#include "dsp/SelectablePitch.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
using Clock=std::chrono::steady_clock;
using Selection=halcyon::SelectablePitch;
void run(const char* name,int rate,Selection::Engine engine) {
 constexpr int block=128,seconds=4;
 Selection bank;auto t0=Clock::now();bank.prepare(rate,2,-7,false,true,engine);
 double prepare=std::chrono::duration<double,std::milli>(Clock::now()-t0).count();
 float l[block],r[block],a[block],b[block];const float* in[]={l,r};float* out[]={a,b};
 std::vector<double> times;times.reserve(rate*seconds/block+1);
 double total=0;int late=0;
 for(int pos=0;pos<rate*seconds;pos+=block) {
  int n=std::min(block,rate*seconds-pos);
  for(int i=0;i<n;++i){l[i]=float(.2*std::sin((pos+i)*.027));r[i]=float(.16*std::sin((pos+i)*.041));}
  auto begin=Clock::now();bank.process(in,out,n,-7,false,true);auto end=Clock::now();
  double duration=std::chrono::duration<double>(end-begin).count();total+=duration;late+=duration>double(n)/rate;times.push_back(duration*1000);
 }
 std::sort(times.begin(),times.end());
 std::printf("%s,%d,%d,%d,%.3f,%.5f,%.4f,%.4f,%d,%zu,%u\n",name,rate,block,bank.latencySamples(),prepare,total/seconds,times[size_t((times.size()-1)*.99)],times.back(),late,times.size(),bank.diagnosticCount());
}
int main(){
 std::puts("engine,rate,block,latency_samples,prepare_ms,realtime_factor,p99_ms,max_ms,deadline_misses,callbacks,diagnostics");
 for(int rate:{48000,96000}) {
  run("standard",rate,Selection::Engine::standard);
  run("precision",rate,Selection::Engine::precision);
 }
}
