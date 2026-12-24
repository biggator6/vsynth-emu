// VSynthEmuVc2PlayTest's checks of Breath, the mic's volume as a controller (v813; HARDWARE_FIRMWARE.md {#vc2-breath}),
// on rom.4's default patch with OSC 1 alone, which hears no mic, its pitch on the Matrix's first row: the held note's
// zero crossings with the mic silent and sounding.  By the source BREATH, by a controller of the assign's number, with
// the assign OFF, as it starts, and back once the mic is silent; from a session saved with it on; then the host's run,
// the processor against the part driven directly, round the effects and through them, bit for bit.
#include "Vc2PlayDirect.h"
#include "Vc2PlayRig.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/XtEncoded.h"
#include <cmath>
#include <cstdio>

namespace {
constexpr double kRate = 44100.0;
constexpr int kKey = 69, kBlocks = 60;
constexpr int kVocoder = 0x193, kTva = 0x2d9, kOscOn = 0x2e4;          // [FW] the Vocoder, TVA and OSC 1 Switches
constexpr int kSource = 0x16a, kDest = 0x16b, kSens = 0x16c;           // [FW] the Matrix's first row
constexpr int kBreath = 109, kOscPitch = 1, kFull = 63, kSome = 17;    // [FW] BREATH; OSC1-PITCH; CC17 as itself
constexpr int kAssign = 0xba, kOff = 0, kCc02 = 2;
constexpr int kStill = 3;   // crossings a held note's count may stand from another's, by where it starts

// The note `p` holds (struck first with `strike`), the mic sounding or not: the output's zero crossings
int crossings(VSynthEmuProcessor& p, bool strike, bool mic) {
    juce::AudioBuffer<float> buf(2, kVc2PlayBlock);
    int n = 0;
    float last = 0.0f;
    for (int b = 0; b < kBlocks; ++b) {
        for (int i = 0; i < kVc2PlayBlock; ++i)
            for (int s = 0; s < 2; ++s) buf.setSample(s, i, mic ? vc2PlayInput(b * kVc2PlayBlock + i, s) : 0.0f);
        juce::MidiBuffer midi;
        if (b == 0 && strike) midi.addEvent(juce::MidiMessage::noteOn(1, kKey, juce::uint8(100)), 0);
        p.processBlock(buf, midi);
        for (int i = 0; i < kVc2PlayBlock; ++i) {
            const float x = buf.getSample(0, i);
            n += (last < 0.0f) != (x < 0.0f) ? 1 : 0;
            last = x;
        }
    }
    return n;
}

juce::File breathPatch(TestChecks& check, const juce::File& work, int source) {
    return vc2PlayPatch(check, work, "breath" + juce::String(source),
                        { { kVocoder, 0 }, { kTva, 1 }, { kOscOn, 1 }, { kSource, source }, { kDest, kOscPitch },
                          { kSens, kFull } });
}

struct BreathCase {
    const char* what;
    int source, assign;   // the Matrix's, and Breath's Voice Assign
    bool effects, moves;
};
constexpr BreathCase kCases[] = {
    { "BREATH on CC02", kBreath, kCc02, false, true },
    { "BREATH through the effects", kBreath, kCc02, true, true },
    { "the assign's own controller", kSome, kSome, false, true },
    { "a controller that isn't the assign's", kSome, kCc02, false, false },
    { "the assign OFF, as it starts", kBreath, kOff, false, false },
};

juce::RangedAudioParameter& assignOf(VSynthEmuProcessor& p) {
    return *p.apvts.getParameter(vc2HostParamId(kAssign, 0, 0));
}
void assignTo(VSynthEmuProcessor& p, int number) {
    juce::RangedAudioParameter& a = assignOf(p);
    a.setValueNotifyingHost(a.convertTo0to1((float)number));
    p.vc2Play().tick();
}

// The held note's pitch by the mic, `p`'s setting as `c` says
void breathMoves(TestChecks& check, VSynthEmuProcessor& p, const BreathCase& c) {
    const int silent = crossings(p, true, false), loud = crossings(p, false, true);
    crossings(p, false, false);   // the level falling
    const int after = crossings(p, false, false);
    std::printf("vc2play breath: %s: %d crossings, %d with the mic, %d after it\n", c.what, silent, loud, after);
    check(silent > 0, std::string(c.what) + ": the note should be heard");
    const bool still = std::abs(loud - silent) <= kStill;
    check(still != c.moves, std::string(c.what) + (c.moves ? ": the mic should move the pitch"
                                                          : ": the mic should leave the pitch"));
    check(std::abs(after - silent) <= kStill, std::string(c.what) + ": the pitch should come back in silence");
}

// The host's run on `file`, the assign set at its start and moved in it: the processor against the part driven directly
void breathAsDirect(TestChecks& check, const juce::File& file, bool effects) {
    constexpr int kMovedAt = 90;
    const std::string rom4 = xtSynthVc2RomPath();
    const auto p = effects ? vc2ProcessorWithEffects(check, file, kRate) : vc2Processor(check, file, kRate);
    const std::vector<uint8_t> store = p->vc2PatchStore();
    Vc2PlayDirect direct(&store, effects ? &rom4 : nullptr);
    const Vc2Played r = vc2PlayRun(*p, &direct, [&](int b) {
        if (b == 0 || b == kMovedAt) {
            const int number = b == 0 ? kCc02 : kSome;
            assignTo(*p, number);
            direct.systemEdit({ { kAssign, number } });
        }
        p->vc2Play().tick();
        direct.fxTick();
    });
    std::printf("vc2play breath: %s: %ld samples unlike the part's own, the first at %ld\n",
                effects ? "effects" : "no effects", r.differ, r.first);
    check(r.differ == 0 && r.peak > 0.0, "Breath's part should be the part's own, every sample");
    check(r.allocations == 0 && r.finite, "Breath: allocations in processBlock, or not finite");
}
} // namespace

void vc2PlayBreathChecks(TestChecks& check, const juce::File& work) {
    for (const BreathCase& c : kCases) {
        const auto p = vc2Processor(check, breathPatch(check, work, c.source), kRate);
        const auto starts = (int)std::lround(assignOf(*p).convertFrom0to1(assignOf(*p).getValue()));
        check(starts == kOff, "Breath's assign should start at rom.4's OFF, not " + std::to_string(starts));
        if (c.assign != kOff) assignTo(*p, c.assign);
        vc2Effects(*p, c.effects);
        breathMoves(check, *p, c);
    }
    const juce::File file = breathPatch(check, work, kBreath);
    // A session saved with it on: its part made reads it from the start
    const auto saved = vc2Processor(check, file, kRate);
    assignTo(*saved, kCc02);
    juce::MemoryBlock state;
    saved->getStateInformation(state);
    const auto again = vc2ProcessorFromState(state, kRate);
    breathMoves(check, *again, { "a session with it on", kBreath, kCc02, false, true });
    for (const bool effects : { false, true }) breathAsDirect(check, file, effects);
}
