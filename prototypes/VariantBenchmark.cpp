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
Metrics run(int rate,int seconds,int block,Process process) {
    const int callbacks=rate*seconds/block;
    std::vector<float> l(block),r(block),o(block),p(block);
    const float* in[]={l.data(),r.data()}; float* out[]={o.data(),p.data()};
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
void print(int rate,const char* name,int block,Metrics m) {
    std::cout<<rate<<','<<name<<','<<block<<','<<std::setprecision(7)<<1000.0*block/rate<<','<<m.ratio<<','<<m.p99<<','<<m.maximum<<','<<m.over<<'\n';
}
}
int main(int argc,char** argv) {
    std::cout<<"rate,configuration,block,deadline_ms,realtime_factor,p99_ms,max_ms,over_deadline_count\n";
    try {
        bool smoke=false, formant=false, haveBlock=false, havePitch=false;
        int block=128; float pitch=3;
        for(int i=1;i<argc;++i) {
            const std::string arg(argv[i]);
            if(arg=="--smoke" && !smoke) smoke=true;
            else if(arg=="--formant" && !formant) formant=true;
            else if(arg=="--block" && !haveBlock && i+1<argc) {
                haveBlock=true; std::size_t n=0; const std::string value(argv[++i]);
                block=std::stoi(value,&n); if(n!=value.size() || block<1 || block>4096) throw std::runtime_error("block must be an integer between 1 and 4096");
            } else if(arg=="--pitch" && !havePitch && i+1<argc) {
                havePitch=true; std::size_t n=0; const std::string value(argv[++i]);
                pitch=std::stof(value,&n); if(n!=value.size() || !std::isfinite(pitch) || pitch < -13 || pitch > 13) throw std::runtime_error("pitch must be finite and between -13 and 13");
            } else throw std::runtime_error("usage: variant_benchmark [--smoke] [--block 1..4096] [--pitch -13..13] [--formant]");
        }
        const std::vector<int> rates=smoke ? std::vector<int>{48000} : std::vector<int>{96000,88200,48000,44100};
        for(int rate:rates) {
            halcyon::RealtimePitch single;single.prepare(rate,2,pitch,formant);
            print(rate,"single",block,run(rate,smoke?1:4,block,[&](auto i,auto o,int n){single.process(i,o,n,pitch,formant);}));
            halcyon::StereoLinkPitch stereo;stereo.prepare(rate,2,pitch,formant,true);
            print(rate,"stereo_link_bank",block,run(rate,smoke?1:4,block,[&](auto i,auto o,int n){stereo.process(i,o,n,pitch,formant,true);}));
            halcyon::PitchVariants variants;variants.prepare(rate,2,pitch,formant,false,true);
            print(rate,"four_variant_bank",block,run(rate,smoke?1:4,block,[&](auto i,auto o,int n){variants.process(i,o,n,pitch,formant,false,true);}));
            if(single.diagnosticCount() || stereo.diagnosticCount() || variants.diagnosticCount()) throw std::runtime_error("engine diagnostic during benchmark");
        }
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
