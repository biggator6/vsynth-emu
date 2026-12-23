#pragma once
// The buses each mode's processor has (v800; research/VC2_FEATURES_PLAN.md, d-39): a stereo input and output, as since
// v207, and for the VC-2 a second input, "Carrier", a sidechain a host may leave off or unconnected: the outside sound a
// Processor patch vocodes with the mic, INPUT L on the XT with the mic on INPUT R.  The main input stays the mic, so a
// session from before it plays as it did.  The instrument has no such bus.
#include "PluginMode.h"
#include "Vc2PartPlayer.h"
#include <juce_audio_processors/juce_audio_processors.h>

inline constexpr int kCarrierBus = 1;   // the second input bus, the VC-2's alone

// `none` a BusesProperties of the processor's own, its type only a processor's to name
template <class Buses>
Buses busesOf(PluginMode mode, const Buses& none) {
    const juce::AudioChannelSet stereo = juce::AudioChannelSet::stereo();
    const Buses both = none.withInput("Input", stereo, true).withOutput("Output", stereo, true);
    return mode == PluginMode::vc2 ? both.withInput("Carrier", stereo, true) : both;
}

// Audio thread: the carrier's channels in processBlock's buffer, none with the bus off or missing; r none for a mono one
inline Vc2PartPlayer::Sides carrierIn(const juce::AudioProcessor& p, const juce::AudioBuffer<float>& buffer) {
    Vc2PartPlayer::Sides s;
    const int channels = p.getChannelCountOfBus(true, kCarrierBus);
    const int first = channels > 0 ? p.getChannelIndexInProcessBlockBuffer(true, kCarrierBus, 0) : 0;
    if (channels <= 0 || first + channels > buffer.getNumChannels()) return s;
    s.l = buffer.getReadPointer(first);
    s.r = channels > 1 ? buffer.getReadPointer(first + 1) : nullptr;
    return s;
}
