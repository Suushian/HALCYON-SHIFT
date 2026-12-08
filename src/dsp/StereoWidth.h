#pragma once

namespace halcyon {
// Linear mid-side width. `width` is a smoothed multiplier: 0 = mono,
// 1 = unchanged, 2 = double side. The average L/R (mono sum) is preserved.
inline void applyStereoWidth(float& left, float& right, float width) noexcept {
    if (width == 1.0f) return; // exact neutral path
    const float mid = 0.5f * (left + right);
    const float side = 0.5f * (left - right) * width;
    left = mid + side;
    right = mid - side;
}
}
