// VSynthEmuSamplingTest's fourth part (SamplingRig.h; v723; HARDWARE_FIRMWARE.md {#sampler-metronome}): the metronome.
// On the host's tempo and on the plugin's own, Effects off and on, with nothing played:
// - Start counts a measure in, then records: the take begins a measure after the first click;
// - the outs are the ROM's clicks at Metronome Level, each on its beat, an accent on a measure's first, and nothing
//   else; the take kept is silent;
// - REC is silent before Start and after Stop; ALWAYS clicks from Arm; OFF neither clicks nor counts;
// - Start as it counts records at once; Cancel ends it;
// - while the host renders to a file nothing clicks, though the measure is counted; no block allocates.
#include "SamplingRig.h"
#include "TestPlayHead.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
using namespace SamplingRig;
constexpr int kBeatsAMeasure = 3, kLevel = 100, kBeatsRecorded = 4;
constexpr double kNear = 4.0 / 1000.0 * kXtRate;   // frames: the clock's milliseconds, six of them a count
constexpr double kStill = 1.0 / 32768.0;
constexpr double kWordToOut = 0x1p-18;             // a click's sample in the outs, before its level
constexpr long kAround = 500;                      // frames compared each side of a click's loudest

struct Tempo {
    const char* name;
    double bpm;
    bool host;
};
// The plugin's own is the XT's period in whole units, 60000 / BPM (0x894da9a0), which 96 divides and 104 doesn't
constexpr Tempo kTempos[] = { { "host at 90", 90.0, true },
                              { "host at 140", 140.0, true },
                              { "own at 96", 96.0, false } };

struct Clicks {
    TestChecks& check;
    Rig& r;
    const XtMetronomeSound& sound;
    std::string name;
    std::vector<float> outs {};
    long made = 0;

    PluginSampling& s() const { return r.p.sampling(); }
    void block() {
        const auto b = r.block();
        made += r.made;
        for (int i = 0; i < kBlock; ++i) outs.push_back(b.getSample(i % 2, i));   // the sides are one click
    }
    void is(Phase want, const char* when) const {
        check(s().phase() == want,
              name + ": " + when + " it is in phase " + std::to_string(static_cast<int>(s().phase())));
    }
    double loudest() const {
        double most = 0.0;
        for (const float v : outs) most = std::max(most, std::abs(static_cast<double>(v)));
        return most;
    }
    void arm(int type, int measures) {
        s().set(PluginSampling::kMetronome, type);
        s().set(PluginSampling::kCountIn, measures);
        check(armed(r), name + ": not armed");
        outs.clear();
    }
    // Whether the outs have the ROM's click, sample for sample, near frame `beat`
    bool clickNear(double beat, bool accent) const {
        const std::vector<int16_t>& click = accent ? sound.accent : sound.beat;
        const double level = static_cast<double>(sound.gains[kLevel]) * kWordToOut;
        const auto quieter = [](int16_t a, int16_t b) { return std::abs(a) < std::abs(b); };
        const long loud = std::max_element(click.begin(), click.begin() + sound.kBeatFrames, quieter) - click.begin();
        const long first = std::max(0L, loud - kAround), end = loud + kAround;
        for (long at = std::max(0L, std::lround(beat - kNear)); at <= std::lround(beat + kNear); ++at) {
            double off = 0.0;
            for (long i = first; i < end; ++i) {
                const double heard = outs[static_cast<size_t>(at + i)];
                off = std::max(off, std::abs(heard - click[static_cast<size_t>(i)] * level));
            }
            if (off <= kStill) return true;
        }
        return false;
    }
};

// A measure counted in and some beats recorded
void counted(Clicks& c, const Tempo& t, const juce::File& folder) {
    const double beat = 60.0 / t.bpm * kXtRate;
    c.arm(1, 1);
    for (int b = 0; b < 20; ++b) c.block();
    c.check(c.loudest() <= kStill, c.name + ": REC clicks before Start");
    c.outs.clear();
    c.s().start();
    c.block();
    c.is(Phase::counting, "after Start");
    const long blocks = std::lround((kBeatsAMeasure + kBeatsRecorded - 0.5) * beat / kBlock);
    for (long b = 0; b < blocks; ++b) c.block();
    c.is(Phase::recording, "a measure on");
    const auto played = static_cast<double>(c.outs.size());
    c.s().stop();
    c.block();
    c.is(Phase::done, "after Stop");
    const double began = played - c.s().seconds() * kXtRate, measure = kBeatsAMeasure * beat;
    c.check(std::abs(began - measure) < kNear, c.name + ": the take begins at frame " + std::to_string(began) +
                                                   ", the measure ends at " + std::to_string(measure));
    for (int n = 0; n < kBeatsAMeasure + kBeatsRecorded; ++n)
        c.check(c.clickNear(n * beat, n % kBeatsAMeasure == 0),
                c.name + ": beat " + std::to_string(n) + " isn't the ROM's click at frame " + std::to_string(n * beat));
    c.outs.clear();
    for (int b = 0; b < 2 * beat / kBlock; ++b) c.block();
    c.check(c.loudest() <= kStill, c.name + ": it clicks after Stop");
    c.check(kept(c.s(), folder, 0) == Phase::off, c.name + ": not kept");
    const auto wave = readWav(folder.getChildFile("001 Resample.wav"));
    const double peak = wave.getMagnitude(0, wave.getNumSamples());
    c.check(wave.getNumSamples() > 0 && peak <= kStill,
            c.name + ": the click is in the take: " + std::to_string(peak));
    setParam(c.r.p, Params::kOscType, 0.0f);
}

void always(Clicks& c, int measure) {
    c.arm(2, 0);
    for (int b = 0; b < measure; ++b) c.block();
    c.is(Phase::ready, "ALWAYS, armed,");
    c.check(c.loudest() > 0.001, c.name + ": ALWAYS is silent before Start");
    c.s().set(PluginSampling::kClickLevel, 0);
    c.block();
    c.outs.clear();
    for (int b = 0; b < measure; ++b) c.block();
    c.check(c.loudest() <= kStill, c.name + ": Level 0 is heard");
    c.s().set(PluginSampling::kClickLevel, kLevel);
    c.s().start();
    c.block();
    c.is(Phase::recording, "ALWAYS with no Count In, after Start,");
    c.s().stop();
    c.block();
    c.outs.clear();
    for (int b = 0; b < measure; ++b) c.block();
    c.check(c.loudest() <= kStill, c.name + ": ALWAYS clicks once the take is made");
    c.s().cancel();
}

void ended(Clicks& c) {
    c.arm(1, 2);
    c.s().start();
    c.block();
    c.is(Phase::counting, "2 MEASURES, after Start,");
    c.s().start();
    c.block();
    c.is(Phase::recording, "after Start again");
    c.s().cancel();
    c.block();
    c.is(Phase::off, "after Cancel");
    c.arm(0, 2);
    c.s().start();
    for (int b = 0; b < 4; ++b) c.block();
    c.is(Phase::recording, "OFF, after Start,");
    c.check(c.loudest() <= kStill, c.name + ": OFF clicks");
    c.s().cancel();
}

void rendering(Clicks& c, int measure) {
    c.r.p.setNonRealtime(true);
    c.arm(1, 1);
    c.s().start();
    for (int b = 0; b < measure / 2; ++b) c.block();
    c.is(Phase::counting, "rendering, half a measure on,");
    for (int b = 0; b < measure / 2 + 2; ++b) c.block();
    c.is(Phase::recording, "rendering, a measure on,");
    c.check(c.loudest() <= kStill, c.name + ": it clicks as the host renders");
    c.r.p.setNonRealtime(false);
    c.s().cancel();
}

void onTempo(TestChecks& check, Rig& r, const XtMetronomeSound& sound, const Tempo& t, const juce::File& folder) {
    TestPlayHead head;
    head.bpm = t.host ? t.bpm : 77.0;
    r.p.setPlayHead(&head);
    setParam(r.p, Params::kPatchTempo, t.host ? 121.0f : static_cast<float>(t.bpm));
    setParam(r.p, Params::kClockSource, t.host ? 1.0f : 0.0f);
    for (int b = 0; b < kSettle; ++b) r.block();
    Clicks c { check, r, sound, "metronome, " + folder.getFileName().toStdString() };
    c.s().set(PluginSampling::kBeats, kBeatsAMeasure);
    c.s().set(PluginSampling::kUnit, 1);
    c.s().set(PluginSampling::kClickLevel, kLevel);
    folder.createDirectory();
    counted(c, t, folder);
    const int measure = static_cast<int>(kBeatsAMeasure * 60.0 / t.bpm * kXtRate / kBlock) + 2;
    always(c, measure);
    ended(c);
    rendering(c, measure);
    check(c.made == 0, c.name + ": its blocks called the allocator " + std::to_string(c.made) + " times");
    r.p.setPlayHead(nullptr);
}
} // namespace

void samplingClicks(TestChecks& check, const juce::File& rom, const juce::File& work) {
    const auto sound = XtMetronomeSound::load(rom.getFullPathName().toStdString());
    check(sound != nullptr, "metronome: no clicks in the ROM");
    if (!sound) return;
    for (const bool effects : { false, true })
        for (const Tempo& t : kTempos) {
            Rig r(rom, effects);
            onTempo(check, r, *sound, t, work.getChildFile(juce::String(t.name) + (effects ? ", Effects on" : "")));
        }
    Rig r(rom, false);   // the settings left as the rest expects them
    r.p.sampling().set(PluginSampling::kMetronome, 0);
}
