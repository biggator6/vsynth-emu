// A controller learnt on an OSC's Start Offset spans the wave it plays (v699; the user, 2026-12-10: "it doesn't use the
// entire sample across the 0-127 range").  The parameter's range is 0 … 2^24 − 1 samples whatever the wave, so a
// controller over that range put a 2 s wave under its first two values.  Learnt, its 0 … 127 should be the wave's first
// frame to its last, the share between rounded; under STEP its events, as the WAVE page's Start knob turns (v688);
// with no wave the whole range, as before.  Each place the OSC's played wave changes: its encode, the zone panel's move
// to a zone with no wave and back, a patch's load with none (its unload).  Each value read as the synth reads the
// parameter (PluginMidiEdits::read).
#include "MidiLearnSpanTest.h"
#include "TestControls.h"
#include "TestMidi.h"
#include "TestPatches.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginProcessor.h"
#include "../Source/PluginWaveEdit.h"
#include "../Source/PluginZonePanel.h"
#include "../Source/XtPatch.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {
constexpr double kRate = 48000.0;
constexpr int kBlock = 480;
constexpr int kLearnt = 16;            // a controller the firmware edits nothing by, nor the editor sends
constexpr long kXtRate = 44100;        // [MAN XT p. 116] the XT's data is 44.1 kHz: a wave's frames
constexpr long kFrames = 2 * kXtRate;  // the test wave's length
constexpr int kEvents = 8;             // its own events' spaces: an event every quarter second, the end among them
constexpr int32_t kSixteenths = 16;    // a vpdt's events count 1/16 samples
constexpr float kStep = 2.0f;          // [MAN] Playback Mode: RETRIGGER, LEGATO, STEP, EVENT
constexpr int kTop = 127;
constexpr int kPanelZone = 0;          // the zone the panel starts on, and a patch's load puts on the parameters
constexpr int kOtherZone = 1;          // example: zone 2, which the firmware's default patch gives no wave

// The OSC's Start Offset as the synth reads it, a learnt edit's ahead of the parameter
long startOf(VSynthEmuProcessor& p, int osc) {
    const auto* raw = p.apvts.getRawParameterValue(Params::oscId(osc, Params::kStartOffset));
    return std::lround(p.midiIn().edits.read(raw));
}

// The learnt controller at `value`, the Start Offset it gives against the one expected
void sends(TestChecks& check, VSynthEmuProcessor& p, int osc, int value, long expected, const std::string& what) {
    playMessages(p, { controller(kLearnt, value) });
    const long got = startOf(p, osc);
    check(got == expected, what + ": CC " + std::to_string(value) + " gave " + std::to_string(got) + ", not " +
                               std::to_string(expected));
}

// A V-Synth SOLO wave of its own events, kEvents + 1 of them from its start to its end evenly, which Auto keeps
std::vector<int32_t> ownEvents() {
    std::vector<int32_t> at;
    for (int e = 0; e <= kEvents; ++e) at.push_back((int32_t)(kFrames * e / kEvents) * kSixteenths);
    return at;
}

// The share of `units` a value gives, 0 the first and 127 the last, rounded
long shareOf(int value, long units) {
    return std::lround((double)value * (double)(units - 1) / (double)kTop);
}
}  // namespace

void learntStartSpan(TestChecks& check, const juce::File& rom, const juce::File& work, int osc) {
    VSynthEmuProcessor p;
    p.setRomFile(rom);
    setParam(p, Params::oscId(osc, Params::kOscType), 1.0f);   // PCM
    p.prepareToPlay(kRate, kBlock);
    const int start = p.midiIn().edits.indexOf(Params::oscId(osc, Params::kStartOffset));
    p.midiIn().learn.arm(start);
    sends(check, p, osc, kTop, kStartOffsetMax, "no wave: the parameter's whole range, as before");
    check(p.midiIn().learn.parameterOf(kLearnt) == start, "the controller should be learnt for Start Offset");

    p.loadFile(writeSoloWave(work, "learnt_start.wav", kFrames, ownEvents()), osc);
    check(encodesDone(p) && p.hasFileLoaded(osc), "the test wave should load and encode");
    sends(check, p, osc, 0, 0, "a wave: its first frame");
    sends(check, p, osc, kTop / 2 + 1, shareOf(kTop / 2 + 1, kFrames), "its share of the wave's frames");
    sends(check, p, osc, kTop, kFrames - 1, "its last frame");
    check(PluginZonePanel::select(p, kOtherZone), "the panel should move to another zone");
    sends(check, p, osc, kTop, kStartOffsetMax, "the panel on a zone with no wave: the whole range");
    check(PluginZonePanel::select(p, kPanelZone), "and back");
    sends(check, p, osc, kTop, kFrames - 1, "back on the wave's zone: its last frame");

    setParam(p, Params::oscId(osc, Params::kPlaybackMode), kStep);
    const long events = (long)PluginWaveEdits::events(p, osc).size();
    check(events == kEvents + 1, "the wave should play its own events: " + std::to_string(events));
    sends(check, p, osc, kTop, events - 1, "STEP: its last event");
    sends(check, p, osc, kTop / 2 + 1, shareOf(kTop / 2 + 1, events), "STEP: its share of the events");

    // A patch whose OSC names no wave unloads the OSC's (applyPatch): the whole range again
    const auto patches = imagePatches(rom);
    const auto waveless = std::ranges::find_if(
        patches, [osc](const ImagePatch& i) { return xtPatchWaveNumber(i.store, kPanelZone, osc) <= 0; });
    check(waveless != patches.end(), "the image should have a patch whose OSC names no wave");
    if (waveless == patches.end()) return;
    p.applyPatch(waveless->name, waveless->store, kPanelZone, juce::File());
    check(!p.hasFileLoaded(osc), waveless->name + "'s load should leave the OSC no wave");
    sends(check, p, osc, kTop, kStartOffsetMax, "a patch's load with no wave: the whole range again");
    check(encodesDone(p), "the patch's other waves should encode");
}
