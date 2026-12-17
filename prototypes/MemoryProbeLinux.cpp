// Exploratory Linux/glibc heap accounting; includes heap and mmap allocations
// but is not RSS, peak memory, or a portable/host-wide measurement.
#include "dsp/StereoLinkPitch.h"
#include "dsp/PrecisionStereoPitch.h"
#include <malloc.h>
#include <cstdio>
size_t allocated(){auto m=mallinfo2();return m.uordblks+m.hblkhd;}
template<class Bank> void test(const char* name) {
 Bank bank;auto initial=allocated();
 bank.prepare(48000,2,3,false,true);auto stereo=allocated();
 bank.prepare(48000,1,3,false,true);auto mono=allocated();
 std::printf("%s,stereo_allocated_delta,%zu,after_mono_allocated_delta,%zu\n",name,stereo-initial,mono-initial);
}
int main(){test<halcyon::StereoLinkPitch>("realtime");test<halcyon::PrecisionStereoPitch>("precision");}
