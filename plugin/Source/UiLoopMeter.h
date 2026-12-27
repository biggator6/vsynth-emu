#pragma once
// A loop counted in measures and beats, and the Original Tempo they make (v729; the WAVE page's aids, UiWaveAidsRow.h),
// both rom.2's sums (XtFwWaveAids).  The count is the XT's own of the loop at the OSC's tempo until one is set by hand,
// which then stays, the tempo following the loop, until another wave is loaded.
#include "XtFwWaveAids.h"
#include <juce_core/juce_core.h>
#include <optional>

class LoopMeter {
public:
    // What it is made from: the wave, the forward loop's length and the OSC's Original Tempo, × 10,000
    struct Loop {
        juce::String file;
        long frames = 0, length = 0, tempo = 0;
        bool operator==(const Loop&) const = default;
    };
    void follow(const Loop& now);   // made again only when `now` is another
    void setByHand(const XtWaveMeter& meter);
    void keep() { byHand_ = true; }
    const XtWaveMeter& meter() const { return meter_; }
    std::optional<long> tempo() const { return tempo_; }   // × 10,000; none before a loop
    std::optional<Loop> loop() const { return loop_; }

private:
    XtWaveMeter meter_;
    std::optional<Loop> loop_;
    std::optional<long> tempo_;
    bool byHand_ = false;
};
