#pragma once
// The Multi Step Modulator's tracks to MIDI CC (v691; the user's UI list for the next release, 2026-12-08: "multi step
// modulator - add MIDI CC as destination so it can be mapped to any parameter with midi learn", and their choice: into
// the plugin's MIDI learn, as if the DAW had sent it).  Not the XT's.  Each track's MIDI CC is a plugin parameter
// (msm1MidiCc … msm4MidiCc, OFF or CC 1…127, after every other so a host's list keeps its places).  A track given one
// goes to the synth with no destination (kXtMsmCcDest, which no converter asks for), so it runs as the patch has it and
// moves nothing of the sound; and each block it runs its term is that controller's value, 64 + the term (1…127 for the
// steps' −63…+63), sent into MIDI learn (PluginMidiLearn::take) when it changes: a parameter learnt to it moves, one
// being learnt learns it.  A track stopped sends nothing, so what it moved stays where it was left.  The patch, its
// zones and their saves keep the XT's destination: the routing is at the synth's door alone (routed).
#include "PluginMidiLearn.h"
#include "XtSynth.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

class PluginMsmCc {
public:
    static constexpr int kTracks = XtMsmSettings::kTracks;
    static constexpr int kCentre = 64;   // a term of 0's controller value
    static const juce::String& idOf(int track);   // "msm1MidiCc" … "msm4MidiCc"
    static void addParams(std::vector<std::unique_ptr<juce::RangedAudioParameter>>& params);

    explicit PluginMsmCc(juce::AudioProcessorValueTreeState& state);
    int controllerOf(int track) const;   // any thread: the track's controller, 0 for none (and in the VC-2's build)
    // Audio thread: the controls as the synth takes them, each track with a controller on no destination
    XtSynth::Controls routed(XtSynth::Controls c) const;
    // Audio thread, after a block the synth played: each running track's term to its controller, when it changed
    void send(const XtMsm& msm, PluginMidiLearn& learn);

private:
    std::array<const std::atomic<float>*, kTracks> cc_ {};
    std::array<int, kTracks> sent_ {};       // the value last sent, the controller it went to
    std::array<int, kTracks> sentTo_ {};
};
