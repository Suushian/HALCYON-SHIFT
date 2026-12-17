#include "ui/WaveformHistory.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <limits>
#include <thread>
#include <atomic>
using halcyon::ui::WaveformHistory;
static bool near(float a,float b) { return std::abs(a-b)<.0001f; }
int main() {
    WaveformHistory h;
    WaveformHistory::Snapshot a{},b{};
    assert(h.read(a)==0);
    for(const auto p:a) assert(p.minimum==0 && p.maximum==0);
    h.prepare(48000); // one column per 300 samples
    bool discontinuity=false;
    assert(h.read(a,&discontinuity)==1 && discontinuity);
    for(int i=0;i<299;++i) h.push(.25f,-.5f,2);
    assert(h.read(a)==1);
    h.push(.25f,-.5f,2);
    assert(h.read(a,&discontinuity)==2 && !discontinuity && h.read(b)==2);
    assert(near(a.back().minimum,-.5f) && near(a.back().maximum,.25f));
    assert(near(b.back().minimum,-.5f) && near(b.back().maximum,.25f));
    // Correctly handles mono, out-of-range and invalid samples.
    for(int i=0;i<300;++i) h.push(i==0 ? std::numeric_limits<float>::quiet_NaN() : 2.f,0.f,1);
    assert(h.read(a)==3 && a.back().minimum==0 && near(a.back().maximum,1));
    h.prepare(16000);
    assert(h.read(a,&discontinuity)==4 && discontinuity);
    for(const auto p:a) assert(p.minimum==0 && p.maximum==0);
    for(int i=0;i<100;++i) h.push(-2,0,1);
    assert(h.read(a)==5 && near(a.back().minimum,-1) && a.back().maximum==0);
    for(int i=0;i<100;++i) h.push(0,0,0);
    assert(h.read(a)==5); // no channels do not manufacture audio
    // Exercise wraparound in the fixed ring and the newest 200-column window.
    h.prepare(160);
    for(int i=0;i<1200;++i) h.push((i%2) ? .75f : -.25f,0,1);
    assert(h.read(a)==1206);
    for(size_t i=0;i<a.size();++i) {
        if(i%2==0) assert(near(a[i].minimum,-.25f) && a[i].maximum==0);
        else assert(a[i].minimum==0 && near(a[i].maximum,.75f));
    }
    h.clear();
    assert(h.read(a,&discontinuity)==1207 && discontinuity);
    for(const auto p:a) assert(p.minimum==0 && p.maximum==0);
    h.push(.5f,0,1);
    assert(h.read(a,&discontinuity)==1208 && !discontinuity);
    for(size_t i=0;i+1<a.size();++i) assert(a[i].minimum==0 && a[i].maximum==0);
    assert(near(a.back().maximum,.5f));
    // Writer and multiple readers can run together; every pair must be a
    // coherent published frame or silence after a concurrent overwrite.
    WaveformHistory concurrent;concurrent.prepare(160);
    std::atomic<bool> done{false};
    std::thread writer([&] {for(int i=0;i<200000;++i)concurrent.push(-.5f,.75f,2);done.store(true);});
    auto reader=[&] {
        WaveformHistory::Snapshot snapshot{};
        do {
            concurrent.read(snapshot);
            for(auto p:snapshot)
                assert((p.minimum==0 && p.maximum==0) || (near(p.minimum,-.5f) && near(p.maximum,.75f)));
        } while(!done.load());
    };
    std::thread other(reader);reader();writer.join();other.join();
}
