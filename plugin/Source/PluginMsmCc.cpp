// The Multi Step Modulator's tracks to MIDI CC (PluginMsmCc.h, v691)
#include "PluginMsmCc.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr int kControllers = 127;   // CC 1…127; 0, OFF, sends none

const std::array<juce::String, PluginMsmCc::kTracks>& ids() {
    static const std::array<juce::String, PluginMsmCc::kTracks> made = [] {
        std::array<juce::String, PluginMsmCc::kTracks> a;
        for (int t = 0; t < PluginMsmCc::kTracks; ++t) a[(size_t)t] = "msm" + juce::String(t + 1) + "MidiCc";
        return a;
    }();
    return made;
}

} // namespace

const juce::String& PluginMsmCc::idOf(int track) {
    return ids()[(size_t)std::clamp(track, 0, kTracks - 1)];
}

void PluginMsmCc::addParams(std::vector<std::unique_ptr<juce::RangedAudioParameter>>& params) {
    juce::StringArray choices { "OFF" };
    for (int cc = 1; cc <= kControllers; ++cc) choices.add("CC " + juce::String(cc));
    for (int t = 0; t < kTracks; ++t)
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            idOf(t), "MSM Track " + juce::String(t + 1) + " MIDI CC", choices, 0));
}

PluginMsmCc::PluginMsmCc(juce::AudioProcessorValueTreeState& state) {
    for (int t = 0; t < kTracks; ++t) cc_[(size_t)t] = state.getRawParameterValue(idOf(t));
    sent_.fill(-1);
    sentTo_.fill(0);
}

int PluginMsmCc::controllerOf(int track) const {
    const std::atomic<float>* raw = cc_[(size_t)track];
    return raw != nullptr ? std::clamp((int)std::lround(raw->load(std::memory_order_relaxed)), 0, kControllers) : 0;
}

XtSynth::Controls PluginMsmCc::routed(XtSynth::Controls c) const {
    for (int t = 0; t < kTracks; ++t)
        if (controllerOf(t) != 0) c.msm.track[t].dest = kXtMsmCcDest;
    return c;
}

void PluginMsmCc::send(const XtMsm& msm, PluginMidiLearn& learn) {
    for (int t = 0; t < kTracks; ++t) {
        const int cc = controllerOf(t);
        const XtMsmTrack& track = msm.track[t];
        if (cc == 0 || !msm.running || track.on == 0 || track.stopped()) continue;
        const int value = std::clamp(kCentre + (int)track.out, 0, kControllers);
        if (value == sent_[(size_t)t] && cc == sentTo_[(size_t)t]) continue;
        sent_[(size_t)t] = value;
        sentTo_[(size_t)t] = cc;
        learn.take(cc, value);
    }
}
