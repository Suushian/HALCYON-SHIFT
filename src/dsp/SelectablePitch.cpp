#include "SelectablePitch.h"
#include <stdexcept>

namespace halcyon {
void SelectablePitch::prepare(int rate,int channels,float pitch,bool formant,bool linked,Engine engine) {
    // Prepare before replacing the old bank, so a failed prepare leaves the
    // old configuration intact. Both may temporarily exist during prepare.
    if (engine==Engine::standard) {
        auto next=std::make_unique<StereoLinkPitch>();
        next->prepare(rate,channels,pitch,formant,linked);
        precision_.reset();standard_=std::move(next);
    } else if (engine==Engine::precision) {
        auto next=std::make_unique<PrecisionStereoPitch>();
        next->prepare(rate,channels,pitch,formant,linked);
        standard_.reset();precision_=std::move(next);
    } else throw std::invalid_argument("unknown pitch engine");
    selected_=engine;
}
void SelectablePitch::release() noexcept {standard_.reset();precision_.reset();}
void SelectablePitch::reset(float pitch,bool formant,bool linked) noexcept {
    if(standard_)standard_->reset(pitch,formant,linked);
    else if(precision_)precision_->reset(pitch,formant,linked);
}
void SelectablePitch::process(const float* const* input,float* const* output,int samples,float pitch,bool formant,bool linked) noexcept {
    if(standard_)standard_->process(input,output,samples,pitch,formant,linked);
    else if(precision_)precision_->process(input,output,samples,pitch,formant,linked);
}
int SelectablePitch::latencySamples() const noexcept {
    return standard_?standard_->latencySamples():precision_?precision_->latencySamples():0;
}
unsigned SelectablePitch::diagnosticCount() const noexcept {
    return standard_?standard_->diagnosticCount():precision_?precision_->diagnosticCount():0;
}
}
