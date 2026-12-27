// A loop counted in measures and beats (UiLoopMeter.h, v729)
#include "UiLoopMeter.h"

void LoopMeter::follow(const Loop& now) {
    if (loop_ == now) return;
    if (!loop_ || loop_->file != now.file || loop_->frames != now.frames) byHand_ = false;
    if (!byHand_) meter_ = xtFwWaveMeasures(now.length, meter_, now.tempo).value_or(meter_);
    tempo_ = xtFwWaveTempo(now.length, meter_);
    loop_ = now;
}

void LoopMeter::setByHand(const XtWaveMeter& meter) {
    meter_ = meter;
    keep();
    if (loop_) tempo_ = xtFwWaveTempo(loop_->length, meter_);
}
