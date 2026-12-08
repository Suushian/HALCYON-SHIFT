// Offline wall-clock exploration only. No hard real-time guarantees.
#include "dsp/PitchVariants.h"
#include "dsp/StereoLinkPitch.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
struct Metrics { double ratio, p99, maximum; int over; };
template<class Process>
Metrics run(int rate,int seconds,Process process) {
    constexpr int block=128;
    const int callbacks=rate*seconds/block;
    float l[block]{},r[block]{},o[block]{},p[block]{};
    const float* in[]={l,r}; float* out[]={o,p};
    std::vector<double> durations; durations.reserve(callbacks);
    double elapsed=0;
    const double deadline=double(block)/rate;
    int overruns=0;
    for(int step=0;step<callbacks;++step) {
        for(int i=0;i<block;++i) {
            l[i]=float(.2*std::sin(6.283185307179586*220*(step*block+i)/rate));
            r[i]=float(.2*std::sin(6.283185307179586*347*(step*block+i)/rate));
        }
        const auto start=std::chrono::steady_clock::now();
        process(in,out,block);
        const auto stop=std::chrono::steady_clock::now();
        const double duration=std::chrono::duration<double>(stop-start).count();
        elapsed+=duration;durations.push_back(duration);
        if(duration>deadline)++overruns;
        for(int i=0;i<block;++i) if(!std::isfinite(o[i]) || !std::isfinite(p[i])) throw std::runtime_error("non-finite output");
    }
    std::sort(durations.begin(),durations.end());
    return {elapsed/(callbacks*deadline),durations[std::size_t((callbacks-1)*.99)]*1000,durations.back()*1000,overruns};
}
void print(int rate,const char* name,Metrics m) {
    std::cout<<rate<<','<<name<<",128,"<<std::setprecision(7)<<128000.0/rate<<','<<m.ratio<<','<<m.p99<<','<<m.maximum<<','<<m.over<<'\n';
}
}
int main(int argc,char** argv) {
    const bool smoke=argc==2 && std::string(argv[1])=="--smoke";
    if(argc>1 && !smoke) { std::cerr<<"usage: variant_benchmark [--smoke]\n";return 2; }
    std::cout<<"rate,configuration,block,deadline_ms,realtime_factor,p99_ms,max_ms,over_deadline_count\n";
    try {
        const std::vector<int> rates=smoke ? std::vector<int>{48000} : std::vector<int>{44100,48000,88200,96000};
        for(int rate:rates) {
            halcyon::RealtimePitch single;single.prepare(rate,2,3,false);
            print(rate,"single",run(rate,smoke?1:4,[&](auto i,auto o,int n){single.process(i,o,n,3,false);}));
            halcyon::StereoLinkPitch stereo;stereo.prepare(rate,2,3,false,true);
            print(rate,"stereo_link_bank",run(rate,smoke?1:4,[&](auto i,auto o,int n){stereo.process(i,o,n,3,false,true);}));
            halcyon::PitchVariants variants;variants.prepare(rate,2,3,false,false,true);
            print(rate,"four_variant_bank",run(rate,smoke?1:4,[&](auto i,auto o,int n){variants.process(i,o,n,3,false,false,true);}));
            if(single.diagnosticCount() || stereo.diagnosticCount() || variants.diagnosticCount()) throw std::runtime_error("engine diagnostic during benchmark");
        }
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
