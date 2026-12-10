// A learnt controller's span: an OSC's Start Offset over its wave (PluginLearnSpans.h, v699)
#include "PluginLearnSpans.h"
#include "PluginParamIds.h"
#include "PluginStartOffset.h"
#include <algorithm>
#include <cmath>

PluginLearnSpans::PluginLearnSpans(juce::AudioProcessorValueTreeState& state, const PluginMidiEdits& edits) {
    for (int osc = 0; osc < kOscs; ++osc) {
        StartSpan& s = spans_[(size_t)osc];
        s.start = edits.indexOf(Params::oscId(osc, Params::kStartOffset));   // none in the VC-2's build
        s.playback = state.getRawParameterValue(Params::oscId(osc, Params::kPlaybackMode));
    }
}

void PluginLearnSpans::setWave(int osc, long frames, long events) {
    if (osc < 0 || osc >= kOscs) return;
    spans_[(size_t)osc].frames.store(std::max(frames, 0L), std::memory_order_release);
    spans_[(size_t)osc].events.store(std::max(events, 0L), std::memory_order_release);
}

std::optional<float> PluginLearnSpans::value(int index, int value) const {
    if (index < 0) return std::nullopt;
    const auto s = std::ranges::find(spans_, index, &StartSpan::start);
    if (s == spans_.end() || s->playback == nullptr) return std::nullopt;
    const bool counted = std::lround(s->playback->load()) >= kStartOffsetFirstEventMode;   // STEP and EVENT count events
    const long units = (counted ? s->events : s->frames).load(std::memory_order_acquire);
    if (units <= 0) return std::nullopt;   // no wave: the parameter's whole range
    const long last = std::min<long>(units - 1, kStartOffsetMax);
    return (float)std::lround((double)std::clamp(value, 0, kTop) * (double)last / (double)kTop);
}
