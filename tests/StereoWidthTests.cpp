#include "dsp/StereoWidth.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <initializer_list>
int main() {
    const auto near=[](float a,float b){return std::abs(a-b)<1e-6f;};
    for(float w : {0.0f,0.5f,1.0f,2.0f}) {
        float l=0.8f,r=-0.2f;
        halcyon::applyStereoWidth(l,r,w);
        assert(near((l+r)*0.5f,0.3f));
        assert(near((l-r)*0.5f,0.5f*w));
    }
    float neutralL=0.1234567f, neutralR=-0.7654321f;
    const float originalL=neutralL, originalR=neutralR;
    halcyon::applyStereoWidth(neutralL,neutralR,1.0f);
    assert(neutralL==originalL && neutralR==originalR);
    float l=0.4f,r=0.4f;
    halcyon::applyStereoWidth(l,r,2.0f);
    assert(near(l,0.4f)&&near(r,0.4f));
}
