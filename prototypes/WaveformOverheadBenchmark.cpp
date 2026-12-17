// Isolated cost of waveform capture, not a whole-plug-in/host benchmark.
#include "ui/WaveformHistory.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
using Clock=std::chrono::steady_clock;
int main() {
    constexpr int blockSize=128, blocks=112500, rate=48000;
    float left[blockSize],right[blockSize];
    for(int i=0;i<blockSize;++i) {left[i]=.2f*std::sin(i*.1f);right[i]=.2f*std::cos(i*.07f);}
    std::atomic<bool> enabled{false};
    std::printf("capture,simulated_seconds,wall_ms,sequence\n");
    for(int repeat=0;repeat<5;++repeat) for(bool active : {false,true}) {
        enabled.store(active,std::memory_order_relaxed);
        halcyon::ui::WaveformHistory history;history.prepare(rate);
        const auto start=Clock::now();
        for(int b=0;b<blocks;++b) {
            const bool capture=enabled.load(std::memory_order_relaxed);
            if(capture) for(int i=0;i<blockSize;++i) history.push(left[i],right[i],2);
        }
        const auto end=Clock::now();
        const double ms=std::chrono::duration<double,std::milli>(end-start).count();
        std::printf("%s,%.2f,%.4f,%llu\n",active?"on":"off",double(blocks*blockSize)/rate,ms,
                    static_cast<unsigned long long>(history.currentSequence()));
    }
}
