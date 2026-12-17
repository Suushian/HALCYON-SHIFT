#pragma once
#include <cmath>

namespace halcyon {
// Reject non-finite or pathological samples before stateful DSP. Float audio
// is not limited to [-1,1]; this ceiling is +96.3 dBFS, far above normal DAW
// headroom. A faulty upstream processor can emit finite values large enough to
// overflow spectral energy calculations, permanently poisoning engine state.
inline float safeAudioSample(float value) noexcept {
    constexpr float ceiling = 65536.0f;
    return std::isfinite(value) && std::abs(value) <= ceiling ? value : 0.0f;
}
}
