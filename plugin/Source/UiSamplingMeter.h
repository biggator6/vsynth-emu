#pragma once
// The SAMPLING page's bars (v721; out of UiSamplingPage.h in v722, with LEVEL's mark; research/UI_DESIGN.md
// {#sampling-page}).
#include "XtSampling.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <optional>

// The sound's levels: a bar a word, its peak in dB beside it, falling back between reads
class SamplingMeter : public juce::Component {
public:
    void show(const std::array<float, XtTake::kMeters>& now, bool live);
    // v722: LEVEL's trigger, a line over both bars at its decibels; std::nullopt for none
    void mark(std::optional<float> decibels);
    std::optional<float> marked() const { return mark_; }   // for the checks
    void paint(juce::Graphics& g) override;

private:
    std::array<float, XtTake::kMeters> levels_ {};
    std::optional<float> mark_;
};
