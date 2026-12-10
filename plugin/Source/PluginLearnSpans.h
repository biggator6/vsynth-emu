#pragma once
// A learnt controller's span where its parameter's whole range is the wrong one (v699; the user, 2026-12-10: "it
// doesn't use the entire sample across the 0-127 range"): an OSC's Start Offset, whose range is 0 … 2^24 − 1 samples
// (380 s) whatever its wave, so a controller learnt on it put a wave of seconds under its first value or two.  Over the
// wave the OSC plays instead: its first frame to its last, or from STEP its first event to its last
// (kStartOffsetFirstEventMode), as the WAVE page's Start turns (v688); with no wave the whole range, as before.  The plugin's own: neither the XT's
// MIDI nor its Matrix moves Start Offset.  The wave is set wherever the OSC's played wave changes
// (PluginWaveEdits::learnSpan) and read on the audio thread as a controller is taken (PluginMidiLearn::take, the Multi
// Step Modulator's controllers among them); nothing locks or allocates.
#include "PluginMidiEdits.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <optional>

class PluginLearnSpans {
public:
    static constexpr int kOscs = 2;
    static constexpr int kTop = 127;   // a controller's last value
    PluginLearnSpans(juce::AudioProcessorValueTreeState& state, const PluginMidiEdits& edits);
    // Any thread but the audio thread: the wave OSC `osc` plays, its frames and its events; 0 and 0 for none
    void setWave(int osc, long frames, long events);
    // Audio thread: what a controller's `value` (0 … 127) gives the parameter at `index` (PluginMidiEdits'), in its own
    // units, where it has a span: its share of it, 0 the first unit and 127 the last, rounded; none where it hasn't
    std::optional<float> value(int index, int value) const;

private:
    // A Start Offset's span, by its OSC's index: the parameter, what its units are by, and the wave they count
    struct StartSpan {
        int start = -1;                                 // the Start Offset's index in PluginMidiEdits, -1 for none
        const std::atomic<float>* playback = nullptr;   // its OSC's Playback Mode, the choice's index
        std::atomic<long> frames { 0 }, events { 0 };   // its OSC's wave's, 0 for none
    };
    std::array<StartSpan, kOscs> spans_;
};
