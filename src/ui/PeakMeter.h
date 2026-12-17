#pragma once
#include <atomic>
#include <cmath>

namespace halcyon::ui {
// One producer; UI consumes the maximum since its last poll. No allocation.
class PeakMeter {
public:
    static_assert(std::atomic<float>::is_always_lock_free, "meter atomics must be lock-free");
    void add(float value) noexcept {
        if (!std::isfinite(value) || value <= 0.f) return;
        auto previous = peak_.load(std::memory_order_relaxed);
        while (value > previous && !peak_.compare_exchange_weak(previous, value,
                    std::memory_order_relaxed, std::memory_order_relaxed)) {}
    }
    float take() noexcept { return peak_.exchange(0.f, std::memory_order_relaxed); }
    void clear() noexcept { peak_.store(0.f, std::memory_order_relaxed); }
private:
    std::atomic<float> peak_{0.f};
};
}
