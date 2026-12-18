#include "dsp/PitchDetector.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <thread>
#include <vector>

namespace {
// MSVC does not define M_PI without _USE_MATH_DEFINES.
constexpr double pi = 3.14159265358979323846;
struct Notes { std::vector<double> frequencies; };
Notes notes(std::initializer_list<double> values) { return Notes{ std::vector<double>(values) }; }

halcyon::PitchDetector::Reading analyse(const Notes& source) {
    halcyon::PitchDetector detector;
    detector.prepare(48000);
    const int frames = 48000 * 2;
    std::vector<float> mono(static_cast<size_t>(frames));
    for (int i = 0; i < frames; ++i) {
        double value = 0.0;
        for (double frequency : source.frequencies)
            if (frequency > 0.0) value += 0.12 * std::sin(2.0 * pi * frequency * i / 48000.0);
        mono[size_t(i)] = float(value);
    }
    for (int pos = 0; pos < frames; pos += 512)
        detector.push(mono.data() + pos, mono.data() + pos, std::min(512, frames - pos));
    halcyon::PitchDetector::Reading reading;
    for (int attempt = 0; attempt < 30; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(60));
        reading = detector.reading();
        if (reading.valid) break;
    }
    detector.release();
    return reading;
}

halcyon::PitchDetector::Key analyseKey(const std::vector<std::vector<int>>& chords) {
    halcyon::PitchDetector detector;
    detector.prepare(48000);
    const int block = 5760; // 120 ms at 48 kHz
    long long position = 0;
    for (const auto& chord : chords) {
        for (int b = 0; b < 10; ++b) { // 1.2 s per chord, streamed at 2x
            std::vector<float> mono(static_cast<size_t>(block));
            for (int i = 0; i < block; ++i) {
                const double t = double(position + i) / 48000.0;
                double value = 0.0;
                for (int note : chord) {
                    const double f = 440.0 * std::pow(2.0, (note - 69) / 12.0);
                    value += 0.09 * std::sin(2.0 * pi * f * t)
                             + 0.03 * std::sin(4.0 * pi * f * t);
                }
                mono[size_t(i)] = float(value);
            }
            position += block;
            detector.push(mono.data(), nullptr, block);
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
        }
    }
    halcyon::PitchDetector::Key key;
    for (int attempt = 0; attempt < 20; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        key = detector.keyReading();
        if (key.valid) break;
    }
    detector.release();
    return key;
}
}

int main() {
    const auto a2 = analyse(notes({110.0}));
    const auto a3 = analyse(notes({220.0}));
    const auto c4 = analyse(notes({261.63}));
    const auto detuned = analyse(notes({445.0}));
    const auto triad = analyse(notes({110.0, 261.63, 329.63}));
    const auto silence = analyse(notes({0.0}));

    assert(a2.valid && a2.midiNote == 45);
    assert(std::abs(a2.frequency - 110.0f) < 1.0f);
    assert(a3.valid && a3.midiNote == 57);
    assert(c4.valid && c4.midiNote == 60);
    assert(detuned.valid && detuned.midiNote == 69);
    assert(std::abs(detuned.cents - 20.0f) < 6.0f);
    assert(triad.valid && triad.midiNote == 45); // lowest strong partial
    assert(!silence.valid);

    const auto aMinor = analyseKey({{57, 60, 64}, {50, 53, 57}, {52, 56, 59}, {57, 60, 64}});
    assert(aMinor.valid && aMinor.tonic == 9 && aMinor.minor);
    const auto cMajor = analyseKey({{48, 52, 55}, {53, 57, 60}, {55, 59, 62}, {48, 52, 55}});
    assert(cMajor.valid && cMajor.tonic == 0 && !cMajor.minor);
    std::puts("pitch detector tests passed");
    return 0;
}
