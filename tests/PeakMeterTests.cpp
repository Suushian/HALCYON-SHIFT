#include "ui/PeakMeter.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <limits>
int main() {
    halcyon::ui::PeakMeter meter;
    meter.add(.9f); meter.add(.1f); meter.add(0); meter.add(-1);
    assert(meter.take()==.9f);
    assert(meter.take()==0);
    meter.add(std::numeric_limits<float>::quiet_NaN());
    meter.add(std::numeric_limits<float>::infinity());
    assert(meter.take()==0);
    meter.add(.6f); meter.clear(); assert(meter.take()==0);
}
