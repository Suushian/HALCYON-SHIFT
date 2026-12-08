// Offline synthetic measurements only. This is not a realtime audio callback.
#include <signalsmith-stretch/signalsmith-stretch.h>
#include <rubberband/RubberBandLiveShifter.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
constexpr double pi = 3.14159265358979323846;
struct Result {
    double hz, errorCents, realtimeFactor, maxBlockMs;
    int block, latency;
};

template<class Processor>
Result run(int sampleRate, int block, int latency, double semitones, Processor process) {
    const int channels = 2;
    const int frames = ((sampleRate * 4 + block - 1) / block) * block;
    std::vector<float> l(block), r(block), outL(block), outR(block), captured;
    captured.reserve(frames);
    const float* in[] = {l.data(), r.data()};
    float* out[] = {outL.data(), outR.data()};
    double worst = 0, total = 0;
    for (int start = 0; start < frames; start += block) {
        for (int i = 0; i < block; ++i) l[i] = r[i] = float(0.2 * std::sin(2 * pi * 220.0 * (start + i) / sampleRate));
        const auto t0 = std::chrono::steady_clock::now();
        process(in, out, block);
        const auto t1 = std::chrono::steady_clock::now();
        double sec = std::chrono::duration<double>(t1 - t0).count();
        total += sec;
        worst = std::max(worst, sec);
        for (int i = 0; i < block; ++i) {
            if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) throw std::runtime_error("non-finite output");
            captured.push_back(outL[i]);
        }
    }
    // Windowed sinusoidal projection over the last second after warm-up.
    // Raw zero crossings are misleading when a shifter adds harmonics.
    // Search only around the known sine target; this is not a general pitch detector.
    const double target = 220.0 * std::pow(2.0, semitones/12.0);
    const int stride = std::max(1, sampleRate / 24000);
    const int n = sampleRate / stride;
    const int begin = int(captured.size()) - n * stride;
    std::vector<double> windowed(n);
    for (int i = 0; i < n; ++i)
        windowed[i] = captured[begin + i * stride] * (0.5 - 0.5 * std::cos(2.0*pi*i/(n-1)));
    auto magnitude = [&](double hz) {
        const double angle = 2*pi*hz*stride/sampleRate;
        const double cs = std::cos(angle), sn = std::sin(angle);
        double x = 1, y = 0, re = 0, im = 0;
        for (double sample : windowed) {
            re += sample*x; im += sample*y;
            const double nextX = x*cs-y*sn;
            y = y*cs+x*sn; x = nextX;
        }
        return std::hypot(re, im);
    };
    const double step = 0.5;
    double peakHz = target * 0.9, peak = -1;
    for (double f = target*0.9; f <= target*1.1; f += step) {
        const double m = magnitude(f);
        if (m > peak) { peak = m; peakHz = f; }
    }
    if (peak < 1e-5) throw std::runtime_error("insufficient output energy near target");
    // Parabolic interpolation of log-magnitude near the local peak.
    const double a = std::log(std::max(1e-20, magnitude(peakHz-step)));
    const double b = std::log(std::max(1e-20, peak));
    const double c = std::log(std::max(1e-20, magnitude(peakHz+step)));
    const double denominator = a - 2*b + c;
    const double offset = std::abs(denominator) > 1e-12 ? std::clamp(0.5*(a-c)/denominator, -1.0, 1.0) : 0.0;
    const double hz = peakHz + offset*step;
    (void) channels;
    return {hz, 1200.0 * std::log2(hz/target), total / (double(frames)/sampleRate), worst*1000, block, latency};
}
Result runSignalsmith(int rate, double shift) {
    signalsmith::stretch::SignalsmithStretch<float> s(42);
    s.presetDefault(2, float(rate), true);
    s.setTransposeSemitones(float(shift));
    return run(rate, 256, s.inputLatency()+s.outputLatency(), shift,
               [&](const float* const* in, float* const* out, int n) { s.process(in, n, out, n); });
}
Result rubberband(int rate, double shift) {
    using S = RubberBand::RubberBandLiveShifter;
    S s(rate, 2, S::OptionChannelsTogether);
    s.setPitchScale(std::pow(2.0, shift/12.0));
    return run(rate, int(s.getBlockSize()), int(s.getStartDelay()), shift,
               [&](const float* const* in, float* const* out, int) { s.shift(in, out); });
}
}
int main(int argc, char** argv) {
    const bool smoke = argc == 2 && std::string(argv[1]) == "--smoke";
    if (argc > 1 && !smoke) { std::cerr << "usage: pitch_probe [--smoke]\n"; return 2; }
    std::cout << "engine,sample_rate,shift_st,block,reported_latency_samples,hz,error_cents,realtime_factor,max_block_ms\n";
    try {
        const std::vector<double> shifts = smoke ? std::vector<double>{-3, 0, 3} : std::vector<double>{-13,-12,-7,-3,-1,0,1,3,7,12,13,3.37};
        const std::vector<int> rates = smoke ? std::vector<int>{48000} : std::vector<int>{44100,48000,88200,96000};
        for (int rate : rates) for (double shift : shifts) {
            for (int engine = 0; engine < 2; ++engine) {
                const auto r = engine == 0 ? runSignalsmith(rate, shift) : rubberband(rate, shift);
                std::cout << (engine == 0 ? "signalsmith" : "rubberband") << ',' << rate << ',' << shift << ',' << r.block << ',' << r.latency << ',' << std::setprecision(8) << r.hz << ',' << r.errorCents << ',' << r.realtimeFactor << ',' << r.maxBlockMs << '\n';
                if (smoke && std::abs(r.errorCents) > 50.0) throw std::runtime_error("smoke pitch error exceeds 50 cents (sanity check, not a quality gate)");
            }
        }
    } catch (const std::exception& ex) { std::cerr << ex.what() << '\n'; return 1; }
}
