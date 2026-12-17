// Exploratory, wall-clock-only measurements on synthetic stereo audio.
#include "dsp/RealtimePitch.h"
#include "dsp/PrecisionPitch.h"
#include "dsp/PrecisionStereoPitch.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

struct FullPrecisionBank {
    halcyon::PrecisionStereoPitch bank;
    void prepare(int rate,int channels,float pitch,bool formant) { bank.prepare(rate,channels,pitch,formant,true); }
    void process(const float* const* in,float* const* out,int n,float pitch,bool formant) {bank.process(in,out,n,pitch,formant,true);}
    int latencySamples() const {return bank.latencySamples();}
};

template<class Engine>
void run(const char* name,int rate,bool formant) {
    constexpr int block=128;
    Engine engine;engine.prepare(rate,2,-7,formant);
    float l[block],r[block],a[block],b[block];const float* ip[]={l,r};float* op[]={a,b};
    std::vector<double> times;times.reserve(rate*4/block+1);
    for(int pos=0;pos<rate*4;pos+=block) {
        for(int i=0;i<block;++i){l[i]=float(.2*std::sin(6.28318530718*220*(pos+i)/rate));r[i]=float(.16*std::sin(6.28318530718*337*(pos+i)/rate));}
        auto start=std::chrono::steady_clock::now();engine.process(ip,op,block,-7,formant);auto end=std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double,std::milli>(end-start).count());
    }
    double total=0;for(double t:times)total+=t;
    std::sort(times.begin(),times.end());double deadline=1000.0*block/rate;
    auto late=std::count_if(times.begin(),times.end(),[&](double t){return t>deadline;});
    std::cout<<name<<','<<rate<<','<<formant<<','<<block<<','<<engine.latencySamples()<<','<<std::setprecision(7)
             <<total/(1000.0*times.size()*block/rate)<<','<<times[times.size()*99/100]<<','<<times.back()<<','<<late<<'\n';
}
int main() {
 std::cout<<"engine,rate,formant,block,reported_latency,realtime_factor,p99_ms,max_ms,over_deadline\n";
 for(int rate:{44100,48000,96000}) for(bool formant:{false,true}) {
  run<halcyon::RealtimePitch>("rubberband",rate,formant);
  run<halcyon::PrecisionPitch>("signalsmith_240ms",rate,formant);
  run<FullPrecisionBank>("precision_stereo_bank",rate,formant);
 }
}
