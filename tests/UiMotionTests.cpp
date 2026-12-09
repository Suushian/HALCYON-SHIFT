#include "ui/Motion.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <limits>

int main() {
    using halcyon::ui::Motion;
    Motion at30, at60, at144;
    for (int i=0;i<30;++i) at30.advance(1,1.0/30,0.2);
    for (int i=0;i<60;++i) at60.advance(1,1.0/60,0.2);
    for (int i=0;i<144;++i) at144.advance(1,1.0/144,0.2);
    assert(std::abs(at30.value()-at60.value())<1e-5f);
    assert(std::abs(at60.value()-at144.value())<1e-5f);
    assert(at60.value()>0.99f && at60.value()<1.f);
    Motion m;
    assert(m.advance(1,1.0/60,0.045));
    assert(m.value()>0.f && m.value()<1.f);
    for(int i=0;i<120;++i) m.advance(1,1.0/60,0.045);
    assert(m.value()==1.f);
    assert(!m.advance(1,1.0/60,0.045));
    m.reset(0.75f);
    assert(!m.advance(0,0,0.045));
    assert(!m.advance(0,-1,0.045));
    assert(!m.advance(std::numeric_limits<float>::quiet_NaN(),1,0.045));
    assert(!m.advance(0,std::numeric_limits<double>::infinity(),0.045));
    assert(!m.advance(0,1,0));
    assert(m.value()==0.75f);
    assert(m.advance(0,0.01,0.045));
    assert(m.value()>0.f && m.value()<0.75f);
}
