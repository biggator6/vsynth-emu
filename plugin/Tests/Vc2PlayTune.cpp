// VSynthEmuVc2PlayTest's checks of the VC-2's tuning and output EQ as heard (v812; HARDWARE_FIRMWARE.md
// {#vc2-system-settings}), on rom.4's default patch with OSC 1 alone, an analog note past the vocoder.
// - The pitch, by the note's zero crossings against the same note's at the defaults: Master Key Shift an octave up and
//   down, Master Tune 100 cents either way, and both at once; and a note held as the Key Shift moves goes with it.
// - The output EQ through the effects: Total Gain 12 dB down is a quarter of the level, and with its Switch off none.
#include "Vc2PlayRig.h"
#include "../Source/PluginVc2Params.h"
#include <cmath>
#include <cstdio>

namespace {
constexpr double kRate = 44100.0;
constexpr int kKey = 69;
constexpr int kVocoder = 0x193, kTva = 0x2d9, kOscOn = 0x2e4;      // [FW] the Vocoder, TVA and OSC 1 Switches
constexpr int kMasterTune = 0x3e, kKeyShift = 0x3f;                // [FW] in 0.1 cent; in semitones
constexpr int kTotalGain = 0x71, kEqSwitch = 0x72;                 // [FW] 0…30 for -15…+15 dB
constexpr double kNear = 0.01;   // a sixth of a semitone, past the 1 in 600 the crossings count to

// The default note with `sets` (a system parameter's ID, its value), through the effects or not
Vc2KeyHeard noteWith(TestChecks& check, const juce::File& patch, bool effects,
                     std::initializer_list<std::pair<int, int>> sets) {
    const auto p = vc2Processor(check, patch, kRate);
    for (const auto& [id, value] : sets) setParam(*p, vc2HostParamId(id, 0, 0), (float)value);
    vc2Effects(*p, effects);
    return vc2KeyHeard(*p, kKey);
}

double level(const Vc2KeyHeard& h) {
    double sum = 0.0;
    for (const float x : h.out) sum += (double)x * x;
    return std::sqrt(sum / (double)h.out.size());
}

struct Tuned {
    int tune, shift;     // Master Tune, Master Key Shift
    double semitones;    // the pitch they should give, from the defaults'
};
constexpr Tuned kTuned[] = { { 0, 12, 12.0 }, { 0, -12, -12.0 }, { 0, 7, 7.0 }, { 1000, 0, 1.0 }, { -1000, 0, -1.0 },
                             { 1000, -13, -12.0 } };
} // namespace

void vc2PlayTuneChecks(TestChecks& check, const juce::File& work) {
    const juce::File patch = vc2PlayPatch(check, work, "tune", { { kVocoder, 0 }, { kTva, 1 }, { kOscOn, 1 } });
    const Vc2KeyHeard plain = noteWith(check, patch, false, {});
    check(plain.peak > 0.0f && plain.crossings > 0, "the tuning's note should be heard");
    for (const Tuned& t : kTuned) {
        const Vc2KeyHeard h = noteWith(check, patch, false, { { kMasterTune, t.tune }, { kKeyShift, t.shift } });
        const double ratio = (double)h.crossings / plain.crossings, want = std::exp2(t.semitones / 12.0);
        std::printf("vc2play tune: Tune %d, Key Shift %d: %d crossings, %.4f of %d (%.4f)\n", t.tune, t.shift,
                    h.crossings, ratio, plain.crossings, want);
        check(std::abs(ratio / want - 1.0) < kNear, "Master Tune " + std::to_string(t.tune) + " and Key Shift "
                                                        + std::to_string(t.shift) + " should play "
                                                        + std::to_string(t.semitones) + " semitones away");
    }
    // A note held while the Key Shift moves up an octave goes up with it (rom.4's, bit for bit in the play run)
    const auto held = vc2Processor(check, patch, kRate);
    const int before = vc2KeyHeard(*held, kKey).crossings;
    setParam(*held, vc2HostParamId(kKeyShift, 0, 0), 12.0f);
    held->vc2Play().tick();
    const int after = vc2KeyHeard(*held, -1).crossings;
    std::printf("vc2play tune: a held note, the Key Shift moved up an octave: %d crossings, then %d\n", before, after);
    check(std::abs(after / (2.0 * before) - 1.0) < kNear, "a held note should follow the Key Shift");
    constexpr int kDown = -12, kFlatGain = 15;
    constexpr double kNearLevel = 0.02;
    const double flat = level(noteWith(check, patch, true, {}));
    const double down = level(noteWith(check, patch, true, { { kTotalGain, kFlatGain + kDown } })) / flat;
    const double off = level(noteWith(check, patch, true, { { kTotalGain, kFlatGain + kDown }, { kEqSwitch, 0 } })) / flat;
    std::printf("vc2play tune: the output EQ's Total Gain %d dB: %.4f of the level; its Switch off: %.4f\n", kDown,
                down, off);
    check(flat > 0.0, "the note should be heard through the effects");
    check(std::abs(down / std::pow(10.0, kDown / 20.0) - 1.0) < kNearLevel, "Total Gain should turn the output down");
    check(std::abs(off - 1.0) < kNearLevel, "the output EQ's Switch off should leave the output as it was");
}
