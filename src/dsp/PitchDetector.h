#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

namespace halcyon {
// Real-time fundamental-pitch estimate of the input signal.
//
// The audio thread only appends mono samples to a lock-free ring (no locks, no
// allocation). A worker analyses 8192-sample windows every ~120 ms: Hann
// window -> FFT -> spectral peaks with parabolic interpolation -> the lowest
// strong peak in the musical range (the bass/fundamental of the material).
// The result (frequency, MIDI note, cents, confidence) is published through
// atomics, so the UI can display the note and transpose it by the plug-in's
// pitch setting.
class PitchDetector {
public:
    struct Reading {
        float frequency = 0.0f;   // Hz, 0 when invalid
        int midiNote = -1;        // 0..127, -1 when invalid
        float cents = 0.0f;       // -50..50 around the note
        float confidence = 0.0f;  // 0..1
        bool valid = false;
    };

    PitchDetector() = default;
    ~PitchDetector() { release(); }
    PitchDetector(const PitchDetector&) = delete;
    PitchDetector& operator=(const PitchDetector&) = delete;

    // Message thread, processing stopped. Starts the analysis worker.
    void prepare(int sampleRate) {
        release();
        sampleRate_ = std::clamp(sampleRate, 8000, 192000);
        ring_.assign(ringSize, 0.0f);
        frame_.assign(fftSize, 0.0f);
        re_.assign(fftSize, 0.0f);
        im_.assign(fftSize, 0.0f);
        window_.assign(fftSize, 0.0f);
        magnitude_.assign(halfSize, 0.0f);
        bitReverse_.assign(fftSize, 0);
        cosTable_.assign(halfSize, 0.0f);
        sinTable_.assign(halfSize, 0.0f);
        write_.store(0, std::memory_order_relaxed);
        lastSeen_ = 0;
        lastData_ = std::chrono::steady_clock::now();
        smoothedFrequency_ = 0.0f;
        stable_ = 0;
        silence_ = 0;
        publishInvalid();
        buildTables();
        stop_.store(false, std::memory_order_relaxed);
        thread_ = std::thread([this] { run(); });
    }

    // Message thread. Stops and joins the worker; safe to call repeatedly.
    void release() noexcept {
        stop_.store(true, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lock(waitMutex_);
        }
        waitCv_.notify_all();
        if (thread_.joinable()) thread_.join();
    }

    // Audio thread: append the mono mix of the input. Lock-free, allocation-free.
    void push(const float* left, const float* right, int samples) noexcept {
        if (left == nullptr || samples <= 0 || ring_.empty()) return;
        uint64_t w = write_.load(std::memory_order_relaxed);
        for (int i = 0; i < samples; ++i) {
            const float mono = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
            ring_[(w + static_cast<uint64_t>(i)) & (ringSize - 1)] = std::isfinite(mono) ? mono : 0.0f;
        }
        write_.store(w + static_cast<uint64_t>(samples), std::memory_order_release);
    }

    // Any thread.
    Reading reading() const noexcept {
        Reading result;
        result.valid = publishedValid_.load(std::memory_order_acquire);
        result.frequency = publishedFrequency_.load(std::memory_order_relaxed);
        result.midiNote = publishedNote_.load(std::memory_order_relaxed);
        result.cents = publishedCents_.load(std::memory_order_relaxed);
        result.confidence = publishedConfidence_.load(std::memory_order_relaxed);
        return result;
    }

    // Audio thread or host reset: drop the current estimate immediately.
    void reset() noexcept { publishInvalid(); }

private:
    static constexpr int fftBits = 13;
    static constexpr int fftSize = 1 << fftBits;
    static constexpr int halfSize = fftSize / 2;
    static constexpr int ringSize = 16384;
    static constexpr int maxPeaks = 64;

    struct Peak { float frequency; float magnitude; };

    void run() {
        while (!stop_.load(std::memory_order_acquire)) {
            {
                std::unique_lock<std::mutex> lock(waitMutex_);
                waitCv_.wait_for(lock, std::chrono::milliseconds(120),
                                 [this] { return stop_.load(std::memory_order_acquire); });
            }
            if (stop_.load(std::memory_order_acquire)) break;
            analyse();
        }
    }

    void buildTables() {
        for (int i = 0; i < fftSize; ++i) {
            int value = i, reversed = 0;
            for (int bit = 0; bit < fftBits; ++bit) {
                reversed = (reversed << 1) | (value & 1);
                value >>= 1;
            }
            bitReverse_[i] = reversed;
            window_[i] = 0.5f - 0.5f * std::cos(2.0f * 3.14159265358979323846f * float(i) / float(fftSize - 1));
        }
        for (int k = 0; k < halfSize; ++k) {
            const float angle = -2.0f * 3.14159265358979323846f * float(k) / float(fftSize);
            cosTable_[k] = std::cos(angle);
            sinTable_[k] = std::sin(angle);
        }
    }

    void fft() {
        for (int i = 0; i < fftSize; ++i) {
            const int j = bitReverse_[i];
            if (i < j) {
                std::swap(re_[i], re_[j]);
                std::swap(im_[i], im_[j]);
            }
        }
        for (int length = 2; length <= fftSize; length <<= 1) {
            const int half = length >> 1;
            const int step = fftSize / length;
            for (int start = 0; start < fftSize; start += length) {
                for (int j = 0; j < half; ++j) {
                    const float wr = cosTable_[j * step];
                    const float wi = sinTable_[j * step];
                    const int a = start + j, b = a + half;
                    const float tr = re_[b] * wr - im_[b] * wi;
                    const float ti = re_[b] * wi + im_[b] * wr;
                    re_[b] = re_[a] - tr;
                    im_[b] = im_[a] - ti;
                    re_[a] += tr;
                    im_[a] += ti;
                }
            }
        }
    }

    void analyse() {
        if (ring_.empty()) return;
        const uint64_t write = write_.load(std::memory_order_acquire);
        const auto now = std::chrono::steady_clock::now();
        if (write == lastSeen_) {
            if (now - lastData_ > std::chrono::milliseconds(700)) publishInvalid();
            return;
        }
        lastSeen_ = write;
        lastData_ = now;
        if (write < static_cast<uint64_t>(fftSize) + 2048) return;

        // Read safely behind the write head: the writer needs > 20 ms to reach
        // this region, while the copy takes microseconds.
        const uint64_t end = write - 1024;
        const uint64_t start = end - fftSize;
        double energy = 0.0;
        for (int i = 0; i < fftSize; ++i) {
            const float sample = ring_[(start + static_cast<uint64_t>(i)) & (ringSize - 1)];
            frame_[i] = sample;
            energy += double(sample) * sample;
        }
        const double rms = std::sqrt(energy / double(fftSize));
        if (rms < 1.5e-4) {
            if (++silence_ >= 2) publishInvalid();
            return;
        }
        silence_ = 0;

        for (int i = 0; i < fftSize; ++i) {
            re_[i] = frame_[i] * window_[i];
            im_[i] = 0.0f;
        }
        fft();

        const float binHz = float(sampleRate_) / float(fftSize);
        for (int k = 1; k < halfSize; ++k)
            magnitude_[k] = std::sqrt(re_[k] * re_[k] + im_[k] * im_[k]);

        int count = 0;
        float strongest = 0.0f;
        for (int k = 2; k < halfSize - 1 && count < maxPeaks; ++k) {
            const float m = magnitude_[k];
            // Peak picking plus parabolic interpolation avoids window leakage
            // and keeps the frequency estimate sub-bin accurate.
            if (m < 1.0e-4f || m < magnitude_[k - 1] || m < magnitude_[k + 1]) continue;
            const float denominator = magnitude_[k - 1] - 2.0f * m + magnitude_[k + 1];
            float offset = 0.0f;
            if (std::abs(denominator) > 1.0e-9f)
                offset = std::clamp(0.5f * (magnitude_[k - 1] - magnitude_[k + 1]) / denominator, -0.5f, 0.5f);
            const float frequency = (float(k) + offset) * binHz;
            if (frequency < 55.0f || frequency > 1400.0f) continue;
            peaks_[count++] = { frequency, m };
            strongest = std::max(strongest, m);
        }
        if (count == 0 || strongest <= 0.0f) { publishInvalid(); return; }

        // The lowest strong partial is the fundamental/bass of the material.
        int chosen = 0;
        for (int i = 0; i < count; ++i) {
            if (peaks_[i].magnitude >= strongest * 0.22f) { chosen = i; break; }
        }
        const float frequency = peaks_[chosen].frequency;
        const float confidence = std::clamp(peaks_[chosen].magnitude / strongest, 0.0f, 1.0f);

        float midi = 69.0f + 12.0f * std::log2(frequency / 440.0f);
        int note = int(std::lround(midi));
        if (note < 0 || note > 127) { publishInvalid(); return; }

        if (publishedNote_.load(std::memory_order_relaxed) == note && smoothedFrequency_ > 0.0f)
            smoothedFrequency_ = smoothedFrequency_ * 0.8f + frequency * 0.2f;
        else
            smoothedFrequency_ = frequency;

        const float smoothedMidi = 69.0f + 12.0f * std::log2(smoothedFrequency_ / 440.0f);
        const int smoothedNote = int(std::lround(smoothedMidi));
        const float cents = std::clamp((smoothedMidi - float(smoothedNote)) * 100.0f, -50.0f, 50.0f);

        if (smoothedNote != publishedNote_.load(std::memory_order_relaxed)) {
            // Lock immediately after silence, but require two frames before
            // following a note change, so passing notes do not flicker.
            if (!publishedValid_.load(std::memory_order_relaxed) || ++stable_ >= 2) {
                stable_ = 0;
                publish(smoothedFrequency_, smoothedNote, cents, confidence);
            }
            return;
        }
        stable_ = 0;
        publish(smoothedFrequency_, smoothedNote, cents, confidence);
    }

    void publish(float frequency, int note, float cents, float confidence) noexcept {
        publishedFrequency_.store(frequency, std::memory_order_relaxed);
        publishedNote_.store(note, std::memory_order_relaxed);
        publishedCents_.store(cents, std::memory_order_relaxed);
        publishedConfidence_.store(confidence, std::memory_order_relaxed);
        publishedValid_.store(true, std::memory_order_release);
    }
    void publishInvalid() noexcept {
        publishedFrequency_.store(0.0f, std::memory_order_relaxed);
        publishedNote_.store(-1, std::memory_order_relaxed);
        publishedCents_.store(0.0f, std::memory_order_relaxed);
        publishedConfidence_.store(0.0f, std::memory_order_relaxed);
        publishedValid_.store(false, std::memory_order_release);
        smoothedFrequency_ = 0.0f;
    }

    // Large buffers live on the heap: the processor is often stack-allocated
    // by hosts and tests, and 300 kB of arrays would risk a stack overflow.
    std::vector<float> ring_;
    std::atomic<uint64_t> write_{0};
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::mutex waitMutex_;
    std::condition_variable waitCv_;

    std::vector<float> frame_, re_, im_, window_;
    std::vector<float> magnitude_;
    std::vector<int> bitReverse_;
    std::vector<float> cosTable_, sinTable_;
    std::array<Peak, maxPeaks> peaks_{};
    int sampleRate_ = 48000;
    int silence_ = 0, stable_ = 0;
    uint64_t lastSeen_ = 0;
    float smoothedFrequency_ = 0.0f;
    std::chrono::steady_clock::time_point lastData_{};

    std::atomic<float> publishedFrequency_{0.0f};
    std::atomic<int> publishedNote_{-1};
    std::atomic<float> publishedCents_{0.0f};
    std::atomic<float> publishedConfidence_{0.0f};
    std::atomic<bool> publishedValid_{false};
};
}
