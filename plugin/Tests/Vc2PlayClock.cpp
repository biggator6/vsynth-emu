// VSynthEmuVc2PlayTest's clock run (v714; Vc2PartPlayer::hostClock, XtHostClock.h): the VC-2 on the host's transport.
// A patch made for it by rom.4's own setter and writer (Vc2PatchSave.h): a short ANALOG note past the vocoder into the
// MFX, a Stereo Delay of a quarter note, its Patch Tempo 200 BPM.  The delay is what's heard of the tempo: rom.4's note-on
// leaves the LFOs it binds unticked (HARDWARE_FIRMWARE.md, {#vc2-host-clock}).
// - Heard (`followed`): a note's echoes a quarter apart at each tempo in turn, on a host with no play head (the Patch
//   Tempo, and a moved one), at one tempo told, at another, with the transport stopped (it runs on), and with Clock
//   Source on INT (the Patch Tempo again); the tempo rom.4's readers take from the clock object beside it.
// - Bit for bit (`asDirect`) against the part driven directly (Vc2PlayDirect::transport), through the effects: a tempo
//   moved twice, a stop, a locate back and one on; nothing allocated.
#include "TestOnsets.h"
#include "TestPlayHead.h"
#include "Vc2PlayDirect.h"
#include "Vc2PlayRig.h"
#include "../Source/PluginParamIds.h"
#include "../Source/Vc2Params.h"
#include "../Source/Vc2PatchSave.h"
#include <cmath>
#include <cstdio>

namespace {
constexpr double kRate = 44100.0, kMsPerQuarter = 60000.0;   // a quarter's ms at 1 BPM
constexpr int kBlock = kVc2PlayBlock, kPatchBpm = 200, kMovedBpm = 150;
constexpr int kClockSource = 0x43, kPatchTempo = 0x13a;

// [FW] a setting of the run's patch by rom.4's ID, at the value its text says
struct Said {
    int id;
    const char* text;
};
constexpr Said kPatch[] = {
    { 0x193, "OFF" },      // Vocoder Switch
    { 0x2d9, "ON" },       // TVA Switch
    { 0x2e4, "ON" },       // OSC 1 Switch
    { 0x42e, "40" },       // Env 13 (the TVA's) Decay Time
    { 0x42f, "0" },        // its Sustain
    { 0x13d, "ON" },       // MFX Switch
    { 0x5eb, "1/4" },      // Stereo Delay's Delay Time
    { 0x5ee, "+40 %" },    // its Feedback
    { 0x5f0, "0 dB" },     // its two damps' gains
    { 0x5f2, "0 dB" },
    { 0x5f3, "D50:50E" },  // its Balance
};
constexpr int kMfxType = 0x1b7, kStereoDelay = 11;

// The value of an ID that rom.4's text says is `text`; -1 for none
int valueSaying(const Said& s) {
    const XtTypedDesc* t = vc2TypedDesc(s.id);
    const XtParamDesc* d = vc2ParamDesc(s.id);
    const int lo = t != nullptr ? t->min : d->min - d->centre, hi = t != nullptr ? t->max : d->max - d->centre;
    for (int v = lo; v <= hi; ++v)
        if (juce::String(vc2ValueText(s.id, v)).trim() == s.text) return v;
    return -1;
}

// The run's patch as a .p02 in `work`
juce::File patchFile(TestChecks& check, const juce::File& work) {
    std::vector<XtPatchSet> values = { { kPatchTempo, 10 * kPatchBpm }, { kMfxType, kStereoDelay } };
    for (const Said& s : kPatch) {
        const int v = valueSaying(s);
        check(v >= 0, std::string(vc2ParamName(s.id)) + " should have a value that says " + s.text);
        values.push_back({ s.id, v });
    }
    std::vector<uint8_t> store = vc2DefaultStore(), bytes;
    std::string why;
    check(vc2PatchSet(store, values, &why) && vc2PatchWrite(store, bytes, &why), "the clock's patch: " + why);
    const juce::File file = work.getChildFile("clock.p02");
    writeTestFile(file, bytes);
    return file;
}

// The run's processor: the patch, the effects on, their unit made and started
std::unique_ptr<VSynthEmuProcessor> clockProcessor(TestChecks& check, const juce::File& file) {
    auto p = vc2Processor(check, file, kRate);
    setParam(*p, Params::kFxOn, 1.0f);
    p->vc2Play().tick();
    check(p->vc2Play().fx().sink() != nullptr, "the clock run's effects didn't start: " + p->vc2Play().fx().failed());
    return p;
}

// The tempo rom.4's readers take from the part's clock object, in BPM
double tempoRead(const Vc2Synth& part) {
    const Vc2ClockObject& c = part.clockObject;
    return c.external != 0 ? kMsPerQuarter / (4.0 * c.six) : kMsPerQuarter / c.quarterMs;
}

// A stretch of the heard run: what it's called, the host's state, and the tempo to be heard
struct Stretch {
    std::string name;
    double bpm;      // the host's, 0 for no play head
    bool moving;
    int source, patchBpm;   // Clock Source, Patch Tempo
    double heard;    // BPM
};

// `seconds` of the host, a note's on in its first block or none: its level by frames of kFrame
constexpr int kFrame = 128;
std::vector<float> played(VSynthEmuProcessor& p, TestPlayHead& head, double seconds, bool note) {
    juce::AudioBuffer<float> buf(2, kBlock);
    std::vector<float> rms;
    for (int b = 0; b < (int)(seconds * kRate / kBlock); ++b) {
        juce::MidiBuffer midi;
        if (note && b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)100), 0);
        buf.clear();
        p.vc2Play().tick();
        p.processBlock(buf, midi);
        head.passed(kBlock, kRate);
        for (int at = 0; at < kBlock; at += kFrame)
            rms.push_back(frameRms(buf.getReadPointer(0, at), buf.getReadPointer(1, at), kFrame));
    }
    return rms;
}

// The stretch played: its quarter by the sound, the mean spacing of a note and its echoes, after time enough for the
// tempo to be counted and the last note's echoes to go
double quarterHeard(VSynthEmuProcessor& p, TestPlayHead& head, const Stretch& s) {
    constexpr double kSettling = 2.0, kQuarters = 4.0;
    played(p, head, kSettling, false);
    const std::vector<float> rms = played(p, head, kQuarters * kMsPerQuarter / 1000.0 / s.heard, true);
    const std::vector<double> at = onsetsMs(rms, 1000.0 * kFrame / kRate);
    std::printf("vc2play clock: %s: a note and its echoes at%s ms\n", s.name.c_str(), said(at).c_str());
    return at.size() < 2 ? 0.0 : (at.back() - at.front()) / (double)(at.size() - 1);
}

void followed(TestChecks& check, const juce::File& file) {
    auto p = clockProcessor(check, file);
    const juce::String source = vc2HostParamId(kClockSource, 0, 0), tempo = vc2HostParamId(kPatchTempo, 0, 0);
    check(paramValue(*p, source) == 1.0f, "a new instance's Clock Source should be the host's clock");
    TestPlayHead head;
    const Stretch stretches[] = { { "no play head", 0.0, false, 1, kPatchBpm, kPatchBpm },
                                  { "its Patch Tempo moved", 0.0, false, 1, kMovedBpm, kMovedBpm },
                                  { "97.3 told", 97.3, true, 1, kMovedBpm, 97.3 },
                                  { "151.7 told", 151.7, true, 1, kPatchBpm, 151.7 },
                                  { "the transport stopped", 151.7, false, 1, kPatchBpm, 151.7 },
                                  { "Clock Source on INT", 151.7, true, 0, kPatchBpm, kPatchBpm } };
    constexpr double kNear = 0.02;   // rom.4 counts six clocks in whole ms, about 1% at 150 BPM
    for (const Stretch& s : stretches) {
        head.bpm = s.bpm;
        head.moving = s.moving;
        p->setPlayHead(s.bpm > 0.0 ? &head : nullptr);
        setParam(*p, source, (float)s.source);
        setParam(*p, tempo, 10.0f * (float)s.patchBpm);
        const double want = kMsPerQuarter / s.heard, got = quarterHeard(*p, head, s);
        check(std::fabs(got / want - 1.0) < kNear, s.name + ": the delay's quarter is " + std::to_string(got)
                                                       + " ms by its sound, not " + std::to_string(want));
        const double read = tempoRead(p->vc2Play().player()->part());
        check(std::fabs(read / s.heard - 1.0) < kNear, s.name + ": the part reads " + std::to_string(read) + " BPM");
    }
}

// The host's moves by block: a tempo, a place to go to (quarters; below 0 for none), running or not.  The first tempo
// told stands still, so the clocks start from where the part is, not from a place the host goes to
struct Move {
    int block;
    double bpm, to;
    bool moving;
};
constexpr Move kMoves[] = { { 0, 0.0, -1.0, false },    { 12, 97.3, -1.0, false }, { 36, 97.3, 3.37, true },
                            { 60, 151.7, -1.0, true },  { 90, 151.7, -1.0, false }, { 110, 88.1, 0.21, true },
                            { 150, 203.9, 64.03, true } };

void asDirect(TestChecks& check, const juce::File& file) {
    auto p = clockProcessor(check, file);
    const std::vector<uint8_t> store = p->vc2PatchStore();
    const std::string rom4 = xtSynthVc2RomPath();
    Vc2PlayDirect direct(&store, &rom4);
    TestPlayHead head;
    p->setPlayHead(&head);
    int clockOn = 0;
    const Vc2Played r = vc2PlayRun(*p, &direct, [&](int b) {
        if (b > 0) head.passed(kBlock, kRate);
        for (const Move& m : kMoves) {
            if (m.block != b) continue;
            head.bpm = m.bpm;
            head.moving = m.moving;
            if (m.to >= 0.0) head.ppq = m.to;
        }
        p->vc2Play().tick();
        direct.fxTick();
        direct.transport(head.bpm, head.moving, head.ppq);
        clockOn += p->vc2Play().fx().driverValue(kClockSource);
    });
    check(r.differ == 0, "on the host's clock " + std::to_string(r.differ)
                             + " samples differ from the part's own, the first at frame " + std::to_string(r.first));
    check(r.finite && r.peak > 0, "on the host's clock: nothing heard, or a sample out isn't a number");
    check(r.allocations == 0, "on the host's clock: " + std::to_string(r.allocations) + " allocations in processBlock");
    check(clockOn > 0 && clockOn < kVc2PlayBlocks, "the effects' driver should go to the outside clock once it's told");
}
} // namespace

void vc2PlayClockChecks(TestChecks& check, const juce::File& work) {
    const juce::File patch = patchFile(check, work);
    followed(check, patch);
    asDirect(check, patch);
}
