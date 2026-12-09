// VSynthEmuArpPluginTest's checks of the Multi Step Modulator's tracks to MIDI CC (v691; PluginMsmCc.h; the user's UI
// list for the next release, 2026-12-08: "add MIDI CC as destination so it can be mapped to any parameter with midi
// learn"). The analog saw held, the MSM on, track 1 at quarters stepping 0 and +63 by turns (msmSawSetUp), its
// Destination the patch's coarse tune (0), on CC 20, and MIDI learn armed on the patch TVA's Level:
// - the track's controller learnt, and the Level taking 64 and 127 as the steps play, and nothing else;
// - the Destination's term 0 the whole while, and the controls keeping the XT's Destination, not the synth's routing;
// - with the track on no controller, the Destination's term moving and the Level left alone;
// - under Key Sync PART, once the note has ended and the MSM stopped, the Level left where the track last put it.
#include "MsmPluginTest.h"
#include "TestChecks.h"
#include "TestControls.h"
#include "TestMidi.h"
#include "../Source/PluginMsmCc.h"
#include "../Source/PluginParamIds.h"
#include <algorithm>
#include <cstdlib>
#include <set>
#include <string>

namespace {

constexpr int kCc = 20, kKey = 60;
constexpr int kHeld = 300, kEnded = 200;    // blocks of 480: six quarters at 120 BPM held, then the note's end
constexpr int kQuarter = 50;                // blocks of 480 a little past a quarter at 120 BPM
constexpr int kTop = 127;                   // the +63 step's value
constexpr double kRate = 44100.0;
constexpr int kBlock = 480;
constexpr float kOff = 0.0f, kPart = 1.0f;  // Key Sync's OFF and PART

struct Seen {
    std::set<int> levels;     // the TVA's Level after each block the note is held
    int mostTerm = 0;         // the Destination's term at its largest
    int learnt = -1;          // the TVA Level's controller once the note ended
    int dest = -1;            // the controls' track 1 Destination
    int atRelease = -1, afterEnd = -1;   // the Level when the note was let go, and once it had ended
};

Seen run(const juce::File& rom, int cc, float keySync) {
    VSynthEmuProcessor p;
    effectsOff(p);   // v687: the sound round the chip
    p.setRomFile(rom);
    p.prepareToPlay(kRate, kBlock);
    msmSawSetUp(p, true, keySync);
    setParam(p, PluginMsmCc::idOf(0), (float)cc);
    const int level = p.midiIn().edits.indexOf(Params::kTvaLevel);
    p.midiIn().learn.arm(level);
    Seen seen;
    playMessages(p, { juce::MidiMessage::noteOn(1, kKey, (juce::uint8)100) });
    // held six quarters, then on until a +63 step plays (a quarter at most), so the 64 a stop would send would show
    for (int b = 0; b < kHeld || (b < kHeld + kQuarter && p.currentControls().tvaLevel != kTop); ++b) {
        playMessages(p, {});
        seen.levels.insert(p.currentControls().tvaLevel);
        seen.mostTerm = std::max(seen.mostTerm, std::abs(p.modulation().msm(0)));
    }
    seen.dest = p.currentControls().msm.track[0].dest;
    seen.atRelease = p.currentControls().tvaLevel;
    holdBlocks(p, { juce::MidiMessage::noteOff(1, kKey) }, kEnded);
    seen.afterEnd = p.currentControls().tvaLevel;
    seen.learnt = p.midiIn().learn.controllerOf(level);
    return seen;
}

} // namespace

int msmCcPluginTest(const juce::File& rom, const juce::File& /*work*/) {
    TestChecks check { "msmcc" };
    const VSynthEmuProcessor fresh;   // the four after every other, in the tracks' order, so a host's list keeps its places
    const auto& list = fresh.getParameters();
    bool last = list.size() >= PluginMsmCc::kTracks;
    for (int t = 0; last && t < PluginMsmCc::kTracks; ++t) {
        const auto* prm = dynamic_cast<const juce::RangedAudioParameter*>(list[list.size() - PluginMsmCc::kTracks + t]);
        last = prm != nullptr && prm->paramID == PluginMsmCc::idOf(t);
    }
    check(last, "the tracks' MIDI CC should be the last four parameters, in the tracks' order");
    const Seen on = run(rom, kCc, kOff);
    check(on.learnt == kCc,
          "the track's controller should be learnt for the armed Level: " + std::to_string(on.learnt));
    check(on.levels == std::set<int> { 64, 127 },
          "the Level should take 64 and 127 as the steps 0 and +63 play, and nothing else: "
              + std::to_string(on.levels.size()) + " values, the least " + std::to_string(*on.levels.begin()));
    check(on.mostTerm == 0, "a track on MIDI CC should move nothing of the sound: its Destination's term reached "
                                + std::to_string(on.mostTerm));
    check(on.dest == 0, "the controls should keep the XT's Destination: " + std::to_string(on.dest));
    const Seen off = run(rom, 0, kOff);
    check(off.mostTerm > 0 && off.levels == std::set<int> { 127 },
          "on no controller the track should move its Destination and leave the Level: its term "
              + std::to_string(off.mostTerm));
    const Seen part = run(rom, kCc, kPart);
    check(part.atRelease == kTop && part.afterEnd == kTop && part.levels.size() == 2,
          "a stopped track should send nothing: the Level " + std::to_string(part.atRelease) + " at the release, "
              + std::to_string(part.afterEnd) + " once the note had ended");
    return check.summary();
}
