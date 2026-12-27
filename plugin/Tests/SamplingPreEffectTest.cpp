// VSynthEmuSamplingTest's fifth part (SamplingRig.h; v724; HARDWARE_FIRMWARE.md {#sampler-pre-effects}): the pre-effects
// through the processor, a steady tone into its input, Effects on and off (there the sampler's own chip, d-46):
// - the take's level by its type and each of its settings, the same whichever chip it went through;
// - a setting moved as it is armed reaches the chip with no new Arm, the take and its meter the same one;
// - the outs are what they are with none, and no block allocates.
#include "SamplingRig.h"
#include <array>
#include <cmath>
#include <initializer_list>
#include <utility>

namespace {
using namespace SamplingRig;
using S = PluginSampling;
constexpr double kTone = 1000.0;
constexpr int kTakeBlocks = 60;
constexpr double kReadFrom = 0.6;        // of the take, its level read from there on
constexpr double kAlike = 0.1;           // dB between the two chips' takes

struct Pre {
    const char* name;
    double tone;                         // dB, into the input
    std::initializer_list<std::pair<S::Setting, int>> sets;
    double least, most;                  // dB, the take's
};
const Pre kPres[] = {
    { "OFF", -12.0, { { S::kPreEffect, 0 } }, -12.2, -11.8 },
    { "COMP", -12.0, { { S::kPreEffect, 1 } }, -18.0, -15.0 },
    { "COMP by Sustain", -12.0, { { S::kPreEffect, 1 }, { S::kCompSustain, 127 } }, -27.0, -22.0 },
    { "COMP by Level", -48.0, { { S::kPreEffect, 1 }, { S::kCompLevel, 12 } }, -36.3, -35.7 },
    { "LMT", 0.0, { { S::kPreEffect, 2 } }, -28.0, -15.0 },
    { "LMT by Ratio", 0.0, { { S::kPreEffect, 2 }, { S::kLimitRatio, 0 } }, -14.0, -5.0 },
    // Its Release at 0: at 80 it is a second letting go of the louder tone before it
    { "LMT by Threshold", -12.0, { { S::kPreEffect, 2 }, { S::kLimitThreshold, -12 }, { S::kLimitRelease, 0 } }, -12.2,
      -11.8 },
    { "NS", -48.0, { { S::kPreEffect, 3 }, { S::kNoiseThreshold, -20 } }, -200.0, -58.0 },
};

// A processor with a tone into its input
struct ToneIn {
    Rig r;
    double level = 0.0;                  // times full scale
    long at = 0;
    ToneIn(const juce::File& rom, bool effects) : r(rom, effects) {
        r.input = [this](juce::AudioBuffer<float>& b) {
            for (int i = 0; i < kBlock; ++i, ++at) {
                const double turn = juce::MathConstants<double>::twoPi * kTone * static_cast<double>(at) / kXtRate;
                for (int ch = 0; ch < 2; ++ch) b.setSample(ch, i, static_cast<float>(level * std::sin(turn)));
            }
        };
        r.p.sampling().set(S::kSource, S::kInput);
    }
};

void setPre(PluginSampling& s, const Pre& p) {
    for (int v = S::kPreEffect; v < S::kMetronome; ++v) {
        const auto setting = static_cast<S::Setting>(v);
        s.set(setting, S::range(setting).first);
    }
    for (const auto& [setting, to] : p.sets) s.set(setting, to);
}

// The level of a wave's tone past kReadFrom, its peak in dB
double toneOf(const juce::AudioBuffer<float>& wave) {
    const int from = static_cast<int>(wave.getNumSamples() * kReadFrom);
    const int frames = wave.getNumSamples() - from;
    if (frames <= 0) return 0.0;
    return juce::Decibels::gainToDecibels(wave.getRMSLevel(0, from, frames) * std::sqrt(2.0f), -200.0f);
}

double takenAt(TestChecks& check, ToneIn& in, const Pre& p, const juce::File& folder, const std::string& name) {
    PluginSampling& s = in.r.p.sampling();
    in.level = std::pow(10.0, p.tone / 20.0);
    setPre(s, p);
    check(recorded(in.r, kTakeBlocks), name + ": no take");
    check(in.r.made == 0, name + ": a block called the allocator " + std::to_string(in.r.made) + " times");
    folder.createDirectory();
    check(kept(s, folder, 1) == Phase::off, name + ": not kept");
    const juce::File made = folder.getChildFile(s.get(S::kSource) == S::kInput ? "001 Input.wav" : "001 Resample.wav");
    check(made.existsAsFile(), name + ": no wave kept");
    return toneOf(readWav(made));
}

// Ready with none, then LMT+NS chosen: the level the page shows falls with no Arm, and Start waits for the chip
void movesAsArmed(TestChecks& check, ToneIn& in, const std::string& name) {
    PluginSampling& s = in.r.p.sampling();
    in.level = 1.0;
    setPre(s, kPres[0]);
    check(armed(in.r), name + ": not armed");
    const auto shown = [&] {
        for (int b = 0; b < kSettle; ++b) in.r.block();
        s.meter(0);   // the loudest so far, the change's fades in it: let go
        for (int b = 0; b < kSettle; ++b) in.r.block();
        return s.meter(0);
    };
    const float plain = shown();
    in.r.block();
    s.set(S::kPreEffect, 2);
    check(s.meter(0) > 0.0f, name + ": moved as armed, a new take is made");
    check(s.phase() == Phase::arming, name + ": ready before the chip has the pre-effect");
    for (int b = 0; b < kMostArming && s.phase() == Phase::arming; ++b) in.r.block();
    const float limited = shown();
    check(s.phase() == Phase::ready && plain > 0.0f && limited < 0.5f * plain,
          name + ": moved as armed, the level goes from " + std::to_string(plain) + " to " + std::to_string(limited));
    s.cancel();
}

// RESAMPL through a compressor, the patch's output on MULTI or MAIN: the note's take is the same by either chip, and
// louder by Level's 24 dB than without
void resampledAlike(TestChecks& check, ToneIn& on, ToneIn& off, const juce::File& work, const std::string& output) {
    const Pre through { "", -100.0, { { S::kPreEffect, 1 }, { S::kCompLevel, 24 } }, 0.0, 0.0 };
    const Pre none { "", -100.0, { { S::kPreEffect, 0 } }, 0.0, 0.0 };
    const auto taken = [&](ToneIn& in, const Pre& p, const std::string& name) {
        in.r.p.sampling().set(S::kSource, S::kResample);
        in.r.noteOn();   // one a take: a take kept is loaded, which ends the note
        const double level = takenAt(check, in, p, work.getChildFile(name), name);
        in.r.noteOff();
        in.r.p.sampling().set(S::kSource, S::kInput);
        return level;
    };
    const std::string name = "Pre-effect RESAMPL " + output;
    const double plain = taken(off, none, name + " none");
    const double chip = taken(on, through, name + " on");
    const double own = taken(off, through, name + " off");

    check(chip > plain + 6.0 && std::abs(chip - own) < kAlike,
          name + ": " + std::to_string(chip) + " dB with Effects on, " + std::to_string(own) + " off, " +
              std::to_string(plain) + " without");
}

// The same note from two processors, one armed through a compressor: what is heard is the same to the bit
void heardAlike(TestChecks& check, const juce::File& rom, bool effects, const std::string& name) {
    Rig with(rom, effects), without(rom, effects);
    setPre(with.p.sampling(), kPres[1]);
    for (Rig* each : { &with, &without }) each->noteOn();
    with.p.sampling().arm();
    int unlike = 0;
    for (int b = 0; b < kTakeBlocks; ++b) {
        const auto one = with.block();
        const auto other = without.block();
        for (int i = 0; i < kBlock; ++i) unlike += !juce::exactlyEqual(one.getSample(0, i), other.getSample(0, i));
    }
    check(with.p.sampling().phase() == Phase::ready, name + ": RESAMPL isn't ready through a pre-effect");
    check(unlike == 0, name + ": " + std::to_string(unlike) + " samples heard otherwise");
}
} // namespace

void samplingPreEffects(TestChecks& check, const juce::File& rom, const juce::File& work) {
    ToneIn on(rom, true), off(rom, false);
    for (const Pre& p : kPres) {
        const std::string name = std::string("Pre-effect ") + p.name;
        const double chip = takenAt(check, on, p, work.getChildFile(name + " on"), name + ", Effects on");
        const double own = takenAt(check, off, p, work.getChildFile(name + " off"), name + ", Effects off");
        check(chip > p.least && chip < p.most, name + ": the take is at " + std::to_string(chip) + " dB");
        check(std::abs(chip - own) < kAlike, name + ": with Effects off it is at " + std::to_string(own) + " dB, on " +
                                                 std::to_string(chip));
    }
    const std::array<std::string, 2> outputs { "MULTI", "MAIN" };
    for (size_t to = outputs.size(); to-- > 0;) {   // MULTI last, as the parts after this have it
        for (ToneIn* each : { &on, &off }) setParam(each->r.p, Params::kOutputAssign, static_cast<float>(to));
        resampledAlike(check, on, off, work, outputs[to]);
    }
    for (const bool effects : { true, false }) {
        const std::string name = effects ? "Pre-effect, Effects on" : "Pre-effect, Effects off";
        movesAsArmed(check, effects ? on : off, name);
        heardAlike(check, rom, effects, name);
    }
    setPre(on.r.p.sampling(), kPres[0]);   // the settings are kept, and the parts after this start from them
}
