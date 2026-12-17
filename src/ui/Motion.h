#pragma once
#include <algorithm>
#include <cmath>

namespace halcyon::ui {
// Time-based exponential easing used only by the message-thread presentation.
// The underlying parameter changes immediately; this is not DSP smoothing.
class Motion {
public:
    explicit Motion(float initial=0.f) noexcept : current_(initial) {}
    void reset(float value) noexcept { current_=std::isfinite(value) ? value : 0.f; }
    float value() const noexcept { return current_; }
    bool advance(float target, double seconds, double timeConstant) noexcept {
        if (!std::isfinite(target) || !std::isfinite(seconds) || seconds <= 0 ||
            !std::isfinite(timeConstant) || timeConstant <= 0) return false;
        const float before=current_;
        current_=target + (current_-target)*float(std::exp(-seconds/timeConstant));
        // Stop requesting repaint once close enough, including the final frame.
        if (std::abs(current_-target)<1.e-4f) current_=target;
        return current_!=before;
    }
private:
    float current_;
};
}
