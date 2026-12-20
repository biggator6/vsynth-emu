// VSynthEmuVc2PlayTest's edits under held notes (v713; HARDWARE_FIRMWARE.md {#vc2-edit-message}): an edit reaches the part
// as rom.4's edit message, which keeps its notes sounding, and a patch's load as its patch message, which cuts them.  On
// a processor with two notes held on the saw: every parameter a patch holds, in every zone and COSM a control has, moved
// by the host one after another and the notes counted after each; the TVA's Level, then a filter's Cutoff, down to 0 and
// back heard on the notes as they sound; Patch Tempo at the part's clock; then what stops them on an XT as well: OSC 1's
// Type, and a patch loaded, its own tempo at the clock.  Last, the first edit of a part with no patch.
#include "TestChecks.h"
#include "TestControls.h"
#include "TestPatches.h"
#include "Vc2PlayRig.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/PluginVc2Patch.h"
#include "../Source/Vc2Params.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace {
constexpr double kRate = 44100.0;
constexpr int kNotes[] = { 60, 64 };
constexpr juce::uint8 kVelocity = 100;
constexpr int kStruck = 20, kAnEdit = 1, kSettled = 20;   // host blocks: a strike's, after an edit, and to be heard
constexpr int kReleases = 100;   // at most so many kSettled's for the notes let go to end
constexpr int kTvaLevel = 0x2da, kOscType = 0x2e5, kPatchTempo = 0x13a;   // [FW] TVA Level, OSC 1 Type, Patch Tempo
constexpr int kTempoSet = 900, kQuarterMs = 666;   // 90.0 BPM in tenths, and a quarter's whole ms at it
constexpr int kMinuteTenths = 600000;              // a minute's ms, in a tempo's tenths
// [FW] COSM 1's Type at 10, the TVF's slots (Filter Type 0 the low-pass, Q, Cutoff and its Keyfollow, LFO and Env
// Depths) and the Switch, in the order they're set
constexpr int kCutoff = 0x97b;
constexpr std::pair<int, int> kOpenFilter[] = { { 0x463, 10 }, { 0x977, 0 }, { 0x978, 0 }, { kCutoff, 127 },
                                                { 0x97c, 0 },  { 0x97d, 0 }, { 0x97e, 0 }, { 0x462, 1 } };
constexpr double kSilent = 0.01, kAsBefore = 1.25;   // the notes' RMS as a share of what it was: at Level 0, and back
// [FW] the edits rom.4 stops a sounding note for: Vocoder Sw and Modulator Key Mode (the mode row's All Sound Off,
// 0x89396e20), and what an OSC block's refresh compares (0x893a0150): OSC 1's Type, Analog Waveform, Wave Number, Robot
// Voice Sw and Vari Sw, and the same of OSC 2, kNextOsc on
constexpr int kStopsPart[] = { 0x193, 0x1a2 };
constexpr int kStopsOsc[] = { kOscType, 0x2f1, 0x2fe, 0x311, 0x314 };
constexpr int kNextOsc = 0x34;

bool stopsOnXt(int id) {
    const auto among = [](const auto& ids, int one) { return std::ranges::find(ids, one) != std::end(ids); };
    return among(kStopsPart, id) || among(kStopsOsc, id) || among(kStopsOsc, id - kNextOsc);
}

int sounding(VSynthEmuProcessor& p) { return p.vc2Play().view().sounding.load(); }

// The two notes let go, their releases heard out (else they'd be counted with the new ones, and end among the checks),
// and struck again; how many of the part's voices then sound
int strike(VSynthEmuProcessor& p) {
    for (const int note : kNotes) {
        const auto off = juce::MidiMessage::noteOff(1, note);
        vc2PlayBlocks(p, 1, &off, true);
    }
    for (int k = 0; k < kReleases && sounding(p) > 0; ++k) vc2PlayBlocks(p, kSettled, nullptr, true);
    for (const int note : kNotes) {
        const auto on = juce::MidiMessage::noteOn(1, note, kVelocity);
        vc2PlayBlocks(p, 1, &on, true);
    }
    vc2PlayBlocks(p, kStruck, nullptr, true);
    return sounding(p);
}

// The control thread's tick, as it comes after a host's edit, then `n` blocks; their RMS
double edited(VSynthEmuProcessor& p, int n) {
    p.vc2Play().tick();
    return vc2PlayBlocks(p, n, nullptr, true);
}

// Every stored parameter moved and, with the next one's move, put back: the notes struck once, and again only where an
// edit stopped one
void everyParameter(TestChecks& check, VSynthEmuProcessor& p, const std::string& name) {
    const int held = strike(p);
    int moved = 0, stopped = 0;
    std::string first;
    for (const Vc2HostParam& h : vc2HostParams()) {
        if (h.id < kVc2FirstStored || stopsOnXt(h.id)) continue;
        const float was = paramValue(p, h.paramId);
        vc2PlayMove(p, h.paramId);
        edited(p, kAnEdit);
        ++moved;
        if (sounding(p) != held) {
            if (stopped++ == 0) first = vc2ParamName(h.id) + " (" + h.paramId.toStdString() + ")";
            setParam(p, h.paramId, was);
            edited(p, kAnEdit);
            strike(p);
        }
        setParam(p, h.paramId, was);
    }
    edited(p, kAnEdit);
    stopped += sounding(p) != held ? 1 : 0;   // the last one's
    check(held >= (int)std::size(kNotes), name + "two notes held should sound, not " + std::to_string(held));
    check(stopped == 0, name + std::to_string(stopped) + " of " + std::to_string(moved) +
                            " parameters moved stopped the held notes, the first " + first);
    std::printf("vc2play edits: %s%d parameters moved under %d voices held, %d stopped them\n", name.c_str(), moved,
                held, stopped);
}

// A parameter taken to 0, where it shuts the sound, and put back under the notes: they fall silent and come back, the
// same voices throughout
void heardAsHeld(TestChecks& check, VSynthEmuProcessor& p, int param, const std::string& name) {
    const int held = strike(p);
    const juce::String id = vc2HostParamId(param, 0, 0);
    const float was = paramValue(p, id);
    const double before = vc2PlayBlocks(p, kSettled, nullptr, true);
    setParam(p, id, 0.0f);
    edited(p, kSettled);
    const double down = vc2PlayBlocks(p, kSettled, nullptr, true);
    setParam(p, id, was);
    edited(p, kSettled);
    const double back = vc2PlayBlocks(p, kSettled, nullptr, true);
    const std::string what = name + vc2ParamName(param);
    check(before > 0 && down < kSilent * before, what + " at 0 should silence the held notes");
    check(sounding(p) == held && back < kAsBefore * before && before < kAsBefore * back,
          what + " put back, the held notes should sound as before: RMS " + std::to_string(back) + ", before " +
              std::to_string(before));
}

// COSM 1 made an open low-pass TVF, its cutoff still: what a filter sweep by hand starts from
void openFilter(VSynthEmuProcessor& p) {
    for (const auto& [id, value] : kOpenFilter) setParam(p, vc2HostParamId(id, 0, 0), (float)value);
    edited(p, kAnEdit);
}
} // namespace

void vc2PlayEditChecks(TestChecks& check, const DiskPatch& patch, const juce::File& work) {
    const juce::File file = work.getChildFile(patch.name);
    writeTestFile(file, patch.bytes);
    auto p = vc2Processor(check, file, kRate);
    const std::string name = patch.name + ", edited under held notes: ";
    everyParameter(check, *p, name);
    heardAsHeld(check, *p, kTvaLevel, name);
    openFilter(*p);
    heardAsHeld(check, *p, kCutoff, name);
    setParam(*p, vc2HostParamId(kPatchTempo, 0, 0), (float)kTempoSet);
    edited(*p, kAnEdit);
    const int quarter = p->vc2Play().player()->part().clockObject.quarterMs;
    check(quarter == kQuarterMs, name + "Patch Tempo at 90 should reach the part's clock, a quarter " +
                                     std::to_string(kQuarterMs) + " ms, not " + std::to_string(quarter));
    const int held = strike(*p);
    vc2PlayMove(*p, vc2HostParamId(kOscType, 0, 0));
    edited(*p, kSettled);
    check(sounding(*p) < held, name + "OSC 1 Type moved should stop the held notes, as rom.4 does");
    strike(*p);
    check(p->loadVc2Patch(file), patch.name + " should load again");
    edited(*p, kSettled);
    check(sounding(*p) == 0, name + "a patch loaded should cut the held notes, as rom.4 does");
    const int tempo = (int)std::lround(paramValue(*p, vc2HostParamId(kPatchTempo, 0, 0)));
    const int loaded = p->vc2Play().player()->part().clockObject.quarterMs;
    check(tempo != kTempoSet && loaded == kMinuteTenths / tempo,
          name + "the loaded patch's tempo should reach the clock, not a quarter of " + std::to_string(loaded) + " ms");
    // The first edit of a part with no patch, its store made by it: a session that held none.  Its sound is silent, so
    // the voices are counted and the part's clock read
    VSynthEmuProcessor fresh(PluginMode::vc2);
    effectsOff(fresh);
    juce::MemoryBlock state;
    fresh.getStateInformation(state);
    auto none = vc2ProcessorFromState(state, kRate);
    const int defaults = strike(*none);
    setParam(*none, vc2HostParamId(kPatchTempo, 0, 0), (float)kTempoSet);
    edited(*none, kSettled);
    check(defaults > 0 && sounding(*none) == defaults,
          "with no patch loaded, the first edit should keep the held notes");
    check(none->vc2Play().player()->part().clockObject.quarterMs == kQuarterMs,
          "with no patch loaded, the first edit should reach the part");
}
