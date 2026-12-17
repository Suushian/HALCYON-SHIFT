#pragma once
#include <algorithm>
#include <cmath>

namespace halcyon {
// Wet-only, odd-symmetric soft saturation with first-order antiderivative
// antialiasing (ADAA). No allocation; one history sample per channel.
// `amount` is supplied by the processor's existing parameter smoother.
class Character {
public:
    void reset() noexcept { previous_[0] = previous_[1] = 0.0; }

    float process(float input, float amount, int channel) noexcept {
        if (channel < 0 || channel > 1) return 0.0f;
        const double x = std::isfinite(input) ? std::clamp(double(input), -32.0, 32.0) : 0.0;
        const double previous = previous_[channel];
        previous_[channel] = x; // Keep history current even at neutral.
        const double c = std::isfinite(amount) ? std::clamp(double(amount), 0.0, 1.0) : 0.0;
        if (c == 0.0) return std::isfinite(input) ? input : 0.0f;

        // Normalized low-level gain is sqrt(drive); the parallel clean blend
        // keeps moderate settings subtle and high settings deliberately audible.
        const double drive = 1.0 + 9.0 * c;
        const double a = drive * previous, b = drive * x;
        const double delta = b - a;
        const double shaped = std::abs(delta) < 1.0e-5
            ? curve((a + b) * 0.5)
            : (primitive(b) - primitive(a)) / delta;
        return float((1.0 - c) * x + c * shaped / std::sqrt(drive));
    }
private:
    static double curve(double x) noexcept {
        if (x >= 1.0) return 2.0 / 3.0;
        if (x <= -1.0) return -2.0 / 3.0;
        return x - x*x*x/3.0;
    }
    static double primitive(double x) noexcept {
        const double a = std::abs(x);
        if (a >= 1.0) return (2.0 / 3.0)*a - 0.25;
        const double square = x*x;
        return square*0.5 - square*square/12.0;
    }
    double previous_[2]{};
};
}
