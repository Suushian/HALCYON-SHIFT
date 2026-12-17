#include "PluginProcessor.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <new>

// Counts C++ allocations on the calling thread during processBlock only.
// It is not a comprehensive malloc, third-party allocator, or lock audit.
static thread_local bool trackNew = false;
static std::atomic<int> news{0};
void* operator new(std::size_t n) {
    if (trackNew) ++news;
    if (auto* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

static void set(HalcyonProcessor& p, const char* id, float value) {
    auto* param=p.getParametersState().getParameter(id);
    assert(param != nullptr);
    param->setValueNotifyingHost(param->convertTo0to1(value));
}
int main() {
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;
    juce::ScopedJuceInitialiser_GUI gui;
    constexpr int sizes[] = {1, 17, 64, 127, 256, 512, 777, 2048};
    juce::MidiBuffer midi;
    std::cout << "rate,channels,frames,seconds,elapsed_over_audio,max_block_ms\n";
    for (int rate : {44100,48000,88200,96000}) for(int channels : {1,2}) {
        std::cerr << "stress starting rate=" << rate << " channels=" << channels << "\n";
        HalcyonProcessor p;
        p.setPlayConfigDetails(channels,channels,double(rate),128);
        p.prepareToPlay(rate,128);
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
        long long processed=0;
        double elapsed=0,worst=0;
        for(int step=0; step<240; ++step) {
            // Cover audio capture both with and without a live editor. Editor
            // creation/destruction itself is intentionally outside tracking.
            if(step==120) editor.reset();
            if(step==180) editor.reset(p.createEditor());
            const int count=sizes[step%8];
            // Parameter updates intentionally precede processing, as expected by
            // this engine's per-block snapshot contract.
            set(p,"pitch",(step%24<12) ? -12.f : 12.f);
            set(p,"fine",(step%16<8) ? -100.f : 100.f);
            set(p,"mix",float(step%3)*50.f);
            set(p,"character",float(step%3)*50.f);
            set(p,"stereo_width",float(step%3)*100.f);
            set(p,"mode",float(step%3));
            set(p,"stereo_link",float((step/8)%2));
            set(p,"formant",float(step%2));
            set(p,"bypass",float((step/16)%2));
            juce::AudioBuffer<float> buffer(channels,count);
            for(int ch=0;ch<channels;++ch) for(int i=0;i<count;++i) {
                float sample=float(0.3*std::sin(2.0*3.141592653589793*(210+70*ch)*(processed+i)/rate));
                if(step==0 && i==0) sample=std::numeric_limits<float>::quiet_NaN();
                if(step==1 && i==0) sample=std::numeric_limits<float>::infinity();
                if(step==2 && i==0) sample=std::numeric_limits<float>::denorm_min();
                if(step==3 && i==0) sample=std::numeric_limits<float>::max();
                if(step==4 && i==0) sample=-1e30f;
                buffer.setSample(ch,i,sample);
            }
            const auto before=std::chrono::steady_clock::now();
            trackNew=true;
            if(step%4==0) p.processBlockBypassed(buffer,midi); else p.processBlock(buffer,midi);
            trackNew=false;
            const double duration=std::chrono::duration<double>(std::chrono::steady_clock::now()-before).count();
            elapsed+=duration; worst=std::max(worst,duration); processed+=count;
            for(int ch=0;ch<channels;++ch) for(int i=0;i<count;++i)
                assert(std::isfinite(buffer.getSample(ch,i)));
        }
        juce::AudioBuffer<float> empty(channels,0);
        trackNew=true; p.processBlock(empty,midi); trackNew=false;
        assert(news.load()==0);
        std::cout<<rate<<','<<channels<<','<<processed<<','<<elapsed<<','<<(elapsed/(double(processed)/rate))<<','<<(worst*1000)<<'\n';
        // Reset through the host-facing entry point while tracking C++ new on
        // this thread; repeated requests coalesce until the next callback.
        juce::AudioBuffer<float> flush(channels,128);
        for (int ch=0;ch<channels;++ch) for(int i=0;i<128;++i) flush.setSample(ch,i,0.3f);
        p.processBlock(flush,midi);
        std::cerr << "reset starting rate=" << rate << " channels=" << channels << "\n";
        p.reset(); p.reset();
        for(int block=0;block<80;++block) {
            flush.clear(); trackNew=true; p.processBlock(flush,midi); trackNew=false;
            for(int ch=0;ch<channels;++ch) for(int i=0;i<128;++i)
                if (!(std::abs(flush.getSample(ch,i))<1e-9f)) {
                    std::cerr << "reset silence failure: block=" << block << " channel=" << ch << " frame=" << i << " value=" << flush.getSample(ch,i) << "\n";
                    std::abort();
                }
        }
        if (news.load()!=0) { std::cerr << "reset allocations=" << news.load() << "\n"; std::abort(); }
        if (p.getEngineDiagnosticCount()!=0) {
            std::cerr << "engine diagnostics=" << p.getEngineDiagnosticCount() << " rate=" << rate << " channels=" << channels << "\n";
            std::abort();
        }
        std::cerr << "reset complete\n";
        // Re-prepare must discard old delay contents; dry silence must stay silent.
        set(p,"bypass",1); p.releaseResources(); p.prepareToPlay(rate,128);
        for(int step=0;step<100;++step) {
            juce::AudioBuffer<float> silence(channels,128); silence.clear();
            p.processBlock(silence,midi);
            for(int ch=0;ch<channels;++ch) for(int i=0;i<128;++i) assert(silence.getSample(ch,i)==0);
        }
    }
}
