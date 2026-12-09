#include "dsp/Character.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <limits>
#include <iostream>

constexpr double pi = 3.14159265358979323846;
struct Harmonics { double fundamental{}, third{}, rms{}, dc{}; };
static Harmonics measure(float amount, int rate, double hz, float level) {
    halcyon::Character stage; Harmonics result;
    double sin1=0, cos1=0, sin3=0, cos3=0;
    // Integer-second analysis interval and integer-Hz tones.
    for (int i=0; i<rate*2; ++i) {
        double t=double(i)/rate, phase=2*pi*hz*t;
        float y=stage.process(float(level*std::sin(phase)),amount,0);
        assert(std::isfinite(y));
        if (i<rate) continue;
        result.rms+=double(y)*y; result.dc+=y;
        sin1+=y*std::sin(phase); cos1+=y*std::cos(phase);
        sin3+=y*std::sin(phase*3); cos3+=y*std::cos(phase*3);
    }
    result.fundamental=2*std::hypot(sin1,cos1)/rate;
    result.third=2*std::hypot(sin3,cos3)/rate;
    result.rms=std::sqrt(result.rms/rate); result.dc/=rate;
    return result;
}
int main() {
    halcyon::Character stage;
    for(int i=0;i<10000;++i) {
        const float x=float(.5*std::sin(i*.033));
        assert(stage.process(x,0,0)==x);
        assert(stage.process(x,0,1)==x);
    }
    for(int rate : {44100,48000,96000,192000}) {
        const auto clean=measure(0,rate,1000,.2f), mid=measure(.5f,rate,1000,.2f), strong=measure(1,rate,1000,.2f);
        std::cout << rate << " clean/mid/strong fundamental=" << clean.fundamental << "/" << mid.fundamental << "/" << strong.fundamental
                  << " third=" << clean.third << "/" << mid.third << "/" << strong.third << '\n';
        assert(clean.third < 1e-6);
        assert(mid.third > .001 && strong.third > mid.third*2);
        assert(strong.rms > clean.rms*.8 && strong.rms < clean.rms*2.5);
        assert(std::abs(strong.dc)<1e-6);
    }
    // 9 kHz at 48 kHz: third harmonic at 27 kHz aliases to 21 kHz.
    // Compare with the same instantaneous curve without ADAA. This is a
    // narrow synthetic regression, not a claim that all aliasing is removed.
    { constexpr int rate=48000; double aSin=0,aCos=0,nSin=0,nCos=0;
      stage.reset();
      for(int i=0;i<2*rate;++i) {
        const double phase=2*pi*9000*i/rate, x=.2*std::sin(phase), driven=10*x;
        const double naive=(driven>1?2.0/3:driven< -1?-2.0/3:driven-driven*driven*driven/3)/std::sqrt(10.0);
        const double adaa=stage.process(float(x),1,0);
        if(i>=rate) {double aliased=2*pi*21000*i/rate;
          aSin+=adaa*std::sin(aliased);aCos+=adaa*std::cos(aliased);
          nSin+=naive*std::sin(aliased);nCos+=naive*std::cos(aliased);
        }
      }
      double a=2*std::hypot(aSin,aCos)/rate,n=2*std::hypot(nSin,nCos)/rate;
      std::cout << "alias 21k ADAA/instant=" << a << "/" << n << '\n';
      assert(a<n*.8);
    }
    stage.reset();
    for(int i=0;i<5000;++i) {
        float x=float(.3*std::sin(i*.041)); float c=float(i%1000)/999;
        auto l=stage.process(x,c,0), r=stage.process(x,c,1);
        assert(l==r && std::isfinite(l));
    }
    stage.reset();
    assert(stage.process(0,1,0)==0);
    assert(std::isfinite(stage.process(std::numeric_limits<float>::infinity(),1,0)));
    assert(std::isfinite(stage.process(std::numeric_limits<float>::max(),1,0)));
    stage.reset(); assert(stage.process(0,1,0)==0);
}
