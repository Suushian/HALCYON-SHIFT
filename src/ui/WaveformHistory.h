#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace halcyon::ui {
// One audio producer, any number of independent UI readers. Each atomic slot
// contains its sequence and both extrema, so a reader cannot see a torn pair.
// Fixed storage: no locks, allocations or UI calls on the audio thread.
class WaveformHistory {
public:
    static constexpr std::size_t capacity = 512;
    static constexpr std::size_t displayPoints = 200;
    struct Point { float minimum = 0, maximum = 0; };
    using Snapshot = std::array<Point, displayPoints>;
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
                  "Waveform history needs lock-free 64-bit atomics");

    // Call with the audio callback stopped. Keep the published sequence so UI
    // readers can continue safely across a prepare/reprepare.
    void prepare(double sampleRate) noexcept {
        samplesPerPoint_ = std::isfinite(sampleRate) && sampleRate >= 200.0
            ? std::max(1, int(std::min(sampleRate / 160.0, 1000000.0))) : 1;
        clear();
    }
    // Discontinuity after reset/reprepare: do not join old and new audio.
    // Call on the producer thread or with processing stopped.
    void clear() noexcept {
        count_ = 0; min_ = max_ = 0;
        const auto sequence = ++writeSequence_;
        slots_[sequence % capacity].store(std::uint64_t(std::uint32_t(sequence)) << 32, std::memory_order_release);
        validFrom_.store(sequence, std::memory_order_release);
        published_.store(sequence, std::memory_order_release);
    }
    // Signed extrema across channels avoid cancelling out-of-phase stereo.
    void push(float left, float right, int channels) noexcept {
        if (channels <= 0) return;
        add(left);
        if (channels > 1) add(right);
        if (++count_ < samplesPerPoint_) return;
        count_ = 0;
        const auto lo = static_cast<std::int16_t>(std::round(min_ * 32767.0f));
        const auto hi = static_cast<std::int16_t>(std::round(max_ * 32767.0f));
        const std::uint64_t value = (std::uint64_t(std::uint32_t(++writeSequence_)) << 32)
                                  | (std::uint64_t(std::uint16_t(lo)) << 16)
                                  | std::uint16_t(hi);
        slots_[writeSequence_ % capacity].store(value, std::memory_order_release);
        published_.store(writeSequence_, std::memory_order_release);
        min_ = max_ = 0;
    }
    // Oldest to newest, left padded with silence. A concurrently overwritten
    // slot is safely replaced with silence rather than blocking the callback.
    std::uint64_t currentSequence() const noexcept { return published_.load(std::memory_order_acquire); }
    std::uint64_t read(Snapshot& result, bool* discontinuity = nullptr) const noexcept {
        result.fill({});
        const auto end = published_.load(std::memory_order_acquire);
        const auto validFrom = validFrom_.load(std::memory_order_acquire);
        if (discontinuity) *discontinuity = end != 0 && end <= validFrom;
        const auto count = std::min<std::uint64_t>(end, displayPoints);
        for (std::uint64_t i = 0; i < count; ++i) {
            const auto seq = end - count + i + 1;
            if (seq < validFrom) continue;
            const auto word = slots_[seq % capacity].load(std::memory_order_acquire);
            if (std::uint32_t(word >> 32) != std::uint32_t(seq)) continue;
            const auto decode = [](std::uint16_t v) {
                const int signedValue = v < 32768 ? int(v) : int(v) - 65536;
                return float(signedValue) / 32767.0f;
            };
            result[displayPoints - count + i] = {decode(std::uint16_t(word >> 16)), decode(std::uint16_t(word))};
        }
        return end;
    }
private:
    void add(float value) noexcept {
        value = std::isfinite(value) ? std::max(-1.f, std::min(1.f, value)) : 0.f;
        min_ = std::min(min_, value); max_ = std::max(max_, value);
    }
    std::array<std::atomic<std::uint64_t>, capacity> slots_{};
    std::atomic<std::uint64_t> published_{0}, validFrom_{0};
    std::uint64_t writeSequence_ = 0;
    int samplesPerPoint_ = 1, count_ = 0;
    float min_ = 0, max_ = 0;
};
}
