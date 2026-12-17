// Offline evaluation tool: mono/stereo PCM16 WAV in and out, not a plugin.
#include <signalsmith-stretch/signalsmith-stretch.h>
#include <rubberband/RubberBandLiveShifter.h>
#include "dsp/StereoLinkPitch.h"
#include "dsp/PrecisionStereoPitch.h"
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<unsigned char>;
uint16_t u16(const Bytes& b, size_t p) { return uint16_t(b.at(p)) | uint16_t(b.at(p+1))<<8; }
uint32_t u32(const Bytes& b, size_t p) { return uint32_t(u16(b,p)) | uint32_t(u16(b,p+2))<<16; }
bool id(const Bytes& b, size_t p, const char* s) { return p+4<=b.size() && std::equal(b.begin()+p,b.begin()+p+4,s); }
void put16(std::ostream& o, uint16_t n) { o.put(char(n)); o.put(char(n>>8)); }
void put32(std::ostream& o, uint32_t n) { put16(o,uint16_t(n)); put16(o,uint16_t(n>>16)); }
struct Audio { int channels, rate; std::vector<std::vector<float>> samples; };
Audio readWav(const char* path) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) throw std::runtime_error("cannot open input");
    const auto sz = f.tellg();
    if (sz < 12 || sz > 512*1024*1024) throw std::runtime_error("input size out of range");
    Bytes b(static_cast<size_t>(sz)); f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(b.data()), sz)) throw std::runtime_error("input read failed");
    if (!id(b,0,"RIFF") || !id(b,8,"WAVE") || u32(b,4)+uint64_t(8)>b.size()) throw std::runtime_error("not a valid RIFF/WAVE file");
    size_t fmt=0, dat=0, dataSize=0;
    const size_t limit = size_t(u32(b,4))+8;
    for (size_t p=12; p+8<=limit;) {
        const size_t n=u32(b,p+4), next=p+8+n+(n&1);
        if (next>limit) throw std::runtime_error("truncated WAV chunk");
        if (id(b,p,"fmt ") && n>=16) fmt=p+8;
        if (id(b,p,"data")) { dat=p+8; dataSize=n; }
        p=next;
    }
    if (!fmt || !dat || u16(b,fmt)!=1 || u16(b,fmt+14)!=16) throw std::runtime_error("only PCM 16-bit WAV is supported");
    const int channels=u16(b,fmt+2); const uint32_t rate=u32(b,fmt+4);
    if ((channels!=1 && channels!=2) || rate<8000 || rate>192000 || u16(b,fmt+12)!=channels*2 || dataSize%(channels*2)) throw std::runtime_error("unsupported channels, sample rate or WAV block size");
    const size_t frames=dataSize/(channels*2);
    Audio a{channels,int(rate),std::vector<std::vector<float>>(channels,std::vector<float>(frames))};
    for(size_t i=0;i<frames;++i) for(int c=0;c<channels;++c) {
        uint16_t bits=u16(b,dat+(i*channels+c)*2);
        const int val = bits < 32768 ? int(bits) : int(bits)-65536;
        a.samples[c][i]=float(val)/32768.0f;
    }
    return a;
}
void writeWav(const char* path, const Audio& a) {
    const size_t frames=a.samples[0].size(), bytes=frames*a.channels*2;
    if(bytes>0xffffffffu-36) throw std::runtime_error("output too large");
    std::ofstream f(path,std::ios::binary); if(!f) throw std::runtime_error("cannot open output");
    f.write("RIFF",4); put32(f,uint32_t(36+bytes)); f.write("WAVEfmt ",8); put32(f,16);
    put16(f,1); put16(f,uint16_t(a.channels)); put32(f,uint32_t(a.rate)); put32(f,uint32_t(a.rate*a.channels*2));
    put16(f,uint16_t(a.channels*2)); put16(f,16); f.write("data",4); put32(f,uint32_t(bytes));
    size_t clipped=0;
    for(size_t i=0;i<frames;++i) for(int c=0;c<a.channels;++c) {
        const float x=std::isfinite(a.samples[c][i])?a.samples[c][i]:0.0f;
        if(x>=1.0f || x< -1.0f) ++clipped;
        const int v=std::clamp(int(std::lround(std::clamp(x,-1.0f,1.0f)*32768.0f)),-32768,32767);
        put16(f,static_cast<uint16_t>(v));
    }
    if(!f) throw std::runtime_error("output write failed");
    if(clipped) std::cerr << "warning: clipped " << clipped << " output samples; reduce input level and rerender\n";
}
template<class Process> Audio render(const Audio& input, int block, int delay, Process process) {
    const size_t frames=input.samples[0].size();
    Audio out{input.channels,input.rate,std::vector<std::vector<float>>(input.channels,std::vector<float>(frames))};
    std::vector<std::vector<float>> inBuf(input.channels,std::vector<float>(block)), outBuf=inBuf;
    std::vector<const float*> ip(input.channels); std::vector<float*> op(input.channels);
    for(int c=0;c<input.channels;++c) { ip[c]=inBuf[c].data(); op[c]=outBuf[c].data(); }
    for(size_t start=0; start<frames+size_t(delay); start+=size_t(block)) {
        for(int c=0;c<input.channels;++c) for(int i=0;i<block;++i)
            inBuf[c][i] = start+size_t(i)<frames ? input.samples[c][start+size_t(i)] : 0.0f;
        process(ip.data(),op.data(),block);
        for(int c=0;c<input.channels;++c) for(int i=0;i<block;++i) {
            const size_t position=start+size_t(i);
            if(position>=size_t(delay) && position-size_t(delay)<frames) out.samples[c][position-size_t(delay)]=outBuf[c][i];
        }
    }
    return out;
}
}
int main(int argc,char** argv) {
    if(argc<5 || argc>7) { std::cerr<<"usage: pitch_render <signalsmith|signalsmith-precision|rubberband|rubberband-medium|main-bank|precision-bank> <in-16bit.wav> <out.wav> <semitones> [--formant] [--apart]\n"; return 2; }
    try {
        if(std::string(argv[2])==argv[3]) throw std::runtime_error("input and output must be different files");
        if(std::ifstream(argv[3], std::ios::binary).good()) throw std::runtime_error("output already exists; choose a new path");
        size_t used=0; const std::string arg(argv[4]); const double shift=std::stod(arg,&used);
        if(used!=arg.size() || !std::isfinite(shift) || shift < -13 || shift > 13) throw std::runtime_error("semitones must be finite and between -13 and 13");
        const std::string engine(argv[1]);
        bool formant=false, apart=false;
        for (int i=5; i<argc; ++i) {
            const std::string flag(argv[i]);
            if (flag=="--formant" && !formant) formant=true;
            else if (flag=="--apart" && !apart) apart=true;
            else throw std::runtime_error("unknown or repeated option");
        }
        if ((engine=="signalsmith" || engine=="signalsmith-precision") && (formant || apart)) throw std::runtime_error("options are supported by Rubber Band only");
        const Audio in=readWav(argv[2]);
        if(engine=="main-bank" || engine=="precision-bank") {
            // Render the same wet pitch banks used by the two development
            // plugins, without processor gain/character/mix/mode/width stages.
            if (engine=="main-bank") {
                halcyon::StereoLinkPitch bank;bank.prepare(in.rate,in.channels,float(shift),formant,!apart);
                writeWav(argv[3],render(in,256,bank.latencySamples(),[&](auto i,auto o,int n){bank.process(i,o,n,float(shift),formant,!apart);}));
                if(bank.diagnosticCount()) std::cerr << "warning: " << bank.diagnosticCount() << " engine diagnostics\n";
            } else {
                halcyon::PrecisionStereoPitch bank;bank.prepare(in.rate,in.channels,float(shift),formant,!apart);
                writeWav(argv[3],render(in,256,bank.latencySamples(),[&](auto i,auto o,int n){bank.process(i,o,n,float(shift),formant,!apart);}));
            }
        } else if(engine=="signalsmith" || engine=="signalsmith-precision") {
            signalsmith::stretch::SignalsmithStretch<float> s(42);
            if (engine=="signalsmith-precision") s.configure(in.channels,int(in.rate*.24),int(in.rate*.03),true);
            else s.presetDefault(in.channels,float(in.rate),true);
            s.setTransposeSemitones(float(shift));
            writeWav(argv[3],render(in,256,s.inputLatency()+s.outputLatency(),[&](auto i,auto o,int n){s.process(i,n,o,n);}));
        } else if(engine=="rubberband" || engine=="rubberband-medium") {
            using S=RubberBand::RubberBandLiveShifter;
            const int window = engine=="rubberband-medium" ? S::OptionWindowMedium : S::OptionWindowShort;
            const int channelsOption = apart ? S::OptionChannelsApart : S::OptionChannelsTogether;
            const int formantOption = formant ? S::OptionFormantPreserved : S::OptionFormantShifted;
            S s(in.rate,in.channels,channelsOption | formantOption | window); s.setPitchScale(std::pow(2.0,shift/12));
            writeWav(argv[3],render(in,int(s.getBlockSize()),int(s.getStartDelay()),[&](auto i,auto o,int){s.shift(i,o);}));
        } else throw std::runtime_error("unknown engine");
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
}
