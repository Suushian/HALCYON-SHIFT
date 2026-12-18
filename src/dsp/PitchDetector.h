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
// Real-time fundamental-pitch and key estimate of the input signal.
//
// The audio thread only appends mono samples to a lock-free ring (no locks, no
// allocation). A worker analyses 8192-sample windows every ~120 ms: Hann
// window -> FFT -> spectral peaks with parabolic interpolation -> the lowest
// strong peak in the musical range (the bass/fundamental of the material), plus
// a chroma vector correlated with the Krumhansl major/minor profiles.
// The results are published through atomics, so the UI can show the key and
// the note transposed by the plug-in's pitch setting.
class PitchDetector {
public:
    struct Reading {
        float frequency = 0.0f;   // Hz, 0 when invalid
        int midiNote = -1;        // 0..127, -1 when invalid
        float cents = 0.0f;       // -50..50 around the note
        float confidence = 0.0f;  // 0..1
        bool valid = false;
    };

    struct Key {
        int tonic = -1;          // 0 = C .. 11 = B, -1 when invalid
        bool minor = false;
        float confidence = 0.0f; // 0..1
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
        chroma_.fill(0.0f);
        keyFrames_ = 0;
        candidateTonic_ = -1;
        candidateMinor_ = false;
        candidateCount_ = 0;
        publishInvalid();
        publishKeyInvalid();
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

    // Any thread.
    Key keyReading() const noexcept {
        Key result;
        result.valid = keyPublishedValid_.load(std::memory_order_acquire);
        result.tonic = keyTonic_.load(std::memory_order_relaxed);
        result.minor = keyMinor_.load(std::memory_order_relaxed);
        result.confidence = keyConfidence_.load(std::memory_order_relaxed);
        return result;
    }

    // Audio thread or host reset: drop the current estimate immediately.
    void reset() noexcept { publishInvalid(); publishKeyInvalid(); }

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
            if (now - lastKeyData_ > std::chrono::milliseconds(3000)) publishKeyInvalid();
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
        analyseKey(binHz, now);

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

    // Chroma vector accumulated over roughly twelve seconds, correlated with
    // the Krumhansl major/minor profiles. Published only after the same key
    // repeats for about a second, so a passing chord does not relabel the
    // whole track.
    void analyseKey(float binHz, std::chrono::steady_clock::time_point now) {
        for (auto& value : chroma_) value *= 0.990f;
        for (int k = 1; k < halfSize; ++k) {
            const float frequency = float(k) * binHz;
            if (frequency < 55.0f || frequency > 2500.0f) continue;
            const float midi = 69.0f + 12.0f * std::log2(frequency / 440.0f);
            int pitchClass = int(std::lround(midi)) % 12;
            if (pitchClass < 0) pitchClass += 12;
            chroma_[static_cast<size_t>(pitchClass)] += magnitude_[k];
        }
        lastKeyData_ = now;
        if (++keyFrames_ < 16) return;

        static constexpr float major[12] = {6.35f,2.23f,3.48f,2.33f,4.38f,4.09f,
                                            2.52f,5.19f,2.39f,3.66f,2.29f,2.88f};
        static constexpr float minor[12] = {6.33f,2.68f,3.52f,5.38f,2.60f,3.53f,
                                            2.54f,4.75f,3.98f,2.69f,3.34f,3.17f};
        int bestTonic = -1;
        bool bestMinor = false;
        float best = -2.0f, second = -2.0f;
        for (int tonic = 0; tonic < 12; ++tonic) {
            for (int mode = 0; mode < 2; ++mode) {
                const float score = keyCorrelation(mode == 0 ? major : minor, tonic);
                if (score > best) {
                    second = best; best = score; bestTonic = tonic; bestMinor = mode == 1;
                } else if (score > second) {
                    second = score;
                }
            }
        }
        if (bestTonic < 0 || best < 0.55f) {
            if (++keyWeak_ >= 24) publishKeyInvalid();
            return;
        }
        keyWeak_ = 0;
        if (bestTonic != candidateTonic_ || bestMinor != candidateMinor_) {
            candidateTonic_ = bestTonic;
            candidateMinor_ = bestMinor;
            candidateCount_ = 0;
        }
        const bool same = keyPublishedValid_.load(std::memory_order_relaxed)
                          && keyTonic_.load(std::memory_order_relaxed) == bestTonic
                          && keyMinor_.load(std::memory_order_relaxed) == bestMinor;
        if (!same) {
            if (++candidateCount_ < 5) return;
        }
        const float confidence = std::clamp((best - 0.55f) / 0.35f
                                            + 0.25f * std::clamp(best - second, 0.0f, 0.3f) / 0.3f,
                                            0.0f, 1.0f);
        publishKey(bestTonic, bestMinor, confidence);
    }

    float keyCorrelation(const float* profile, int tonic) const {
        float x[12], y[12];
        float sumX = 0.0f, sumY = 0.0f;
        for (int i = 0; i < 12; ++i) {
            x[i] = chroma_[static_cast<size_t>((tonic + i) % 12)];
            y[i] = profile[i];
            sumX += x[i];
            sumY += y[i];
        }
        const float meanX = sumX / 12.0f, meanY = sumY / 12.0f;
        float covariance = 0.0f, varianceX = 0.0f, varianceY = 0.0f;
        for (int i = 0; i < 12; ++i) {
            const float dx = x[i] - meanX, dy = y[i] - meanY;
            covariance += dx * dy;
            varianceX += dx * dx;
            varianceY += dy * dy;
        }
        if (varianceX <= 1.0e-12f || varianceY <= 1.0e-12f) return 0.0f;
        return covariance / std::sqrt(varianceX * varianceY);
    }

    void publishKey(int tonic, bool minorNote, float confidence) noexcept {
        keyTonic_.store(tonic, std::memory_order_relaxed);
        keyMinor_.store(minorNote, std::memory_order_relaxed);
        keyConfidence_.store(confidence, std::memory_order_relaxed);
        keyPublishedValid_.store(true, std::memory_order_release);
    }
    void publishKeyInvalid() noexcept {
        keyTonic_.store(-1, std::memory_order_relaxed);
        keyMinor_.store(false, std::memory_order_relaxed);
        keyConfidence_.store(0.0f, std::memory_order_relaxed);
        keyPublishedValid_.store(false, std::memory_order_release);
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
    std::array<float, 12> chroma_{};
    int keyFrames_ = 0, keyWeak_ = 0;
    int candidateTonic_ = -1, candidateCount_ = 0;
    bool candidateMinor_ = false;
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

    std::atomic<int> keyTonic_{-1};
    std::atomic<bool> keyMinor_{false};
    std::atomic<float> keyConfidence_{0.0f};
    std::atomic<bool> keyPublishedValid_{false};
    std::chrono::steady_clock::time_point lastKeyData_{};
};
}
