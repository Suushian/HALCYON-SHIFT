#include "OutputStage.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <limits>

static bool near(float a, float b) { return std::fabs(a - b) < 1.0e-5f; }
int main() {
    using namespace halcyon;
    OutputStage stage;
    OutputParameters p;
    float dryL[4] = {1, .5f, -.5f, 0}, dryR[4] = {.2f, .3f, .4f, .5f};
    float wetL[4] = {.25f, .25f, .25f, .25f}, wetR[4] = {.75f, .75f, .75f, .75f};
    float outL[4]{}, outR[4]{};
    const float* dry[] = {dryL, dryR};
    const float* wet[] = {wetL, wetR};
    float* out[] = {outL, outR};
    p.mix = 0;
    stage.prepare(100, p);
    stage.process(dry, dry, wet, out, 2, 4, p);
    assert(near(outL[0], 1) && near(outR[2], .4f));
    p.mix = 1;
    stage.process(dry, dry, wet, out, 2, 4, p);
    assert(near(outL[0], .25f) && near(outR[2], .75f));
    p.mix = .5f;
    p.outputDb = -6.0f;
    const float gain = std::pow(10.0f, 6.0f / 20.0f);
    float trimL[] = {gain, .5f * gain, -.5f * gain, 0};
    float trimR[] = {.2f * gain, .3f * gain, .4f * gain, .5f * gain};
    const float* trimmed[] = {trimL, trimR};
    stage.process(dry, trimmed, wet, out, 2, 4, p);
    assert(near(outL[0], (gain * .5f + .25f * .5f) / gain));
    p.bypass = true;
    stage.process(dry, dry, wet, out, 2, 4, p);
    assert(near(outL[0], dryL[0]) && near(outR[3], dryR[3]));
    // 10 ms fade at 1000 Hz, applied identically across channels and calls.
    p = {};
    stage.prepare(1000, p);
    p.bypass = true;
    stage.process(dry, dry, wet, out, 2, 4, p);
    assert(near(outL[0], .325f) && near(outR[0], .695f));
    stage.process(dry, dry, wet, out, 2, 4, p);
    stage.process(dry, dry, wet, out, 2, 4, p);
    assert(near(outL[1], dryL[1]));
    dryL[0] = std::numeric_limits<float>::quiet_NaN();
    stage.process(dry, dry, wet, out, 2, 4, p);
    assert(std::isfinite(outL[0]) && near(outL[0], 0));
    stage.process(nullptr, nullptr, nullptr, nullptr, 0, 0, p);
}
