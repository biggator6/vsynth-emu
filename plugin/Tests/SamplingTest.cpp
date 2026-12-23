// VSynthEmuSamplingTest <rom.2.bin>: the SAMPLING page's recorder through the processor (v721; PluginSampling.h,
// HARDWARE_FIRMWARE.md {#sampler}).  An analog note, Effects off and on, each Sampling Type at a Pre Gain:
// - Start does nothing before the take is ready: the routing played, or its time without the chip;
// - the wave kept holds MAIN by the XT's law (its words half the outs' floats, their DC taken out by the chip's
//   one-pole), from the take's first frame, to two 16-bit steps;
// - the outs are to the bit a processor's that isn't recording, and no block allocates.
// The rest is SamplingKeepTest.cpp's.  Exit 0 if every check holds.
#include "SamplingRig.h"
#include "TestMain.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {
using namespace SamplingRig;
constexpr int kTakeBlocks = 60;
constexpr int kFurthestLag = 300;    // frames between the outs and the take, either way
constexpr int kLeadBlocks = 20;      // kept before Arm: the one-pole's own start forgotten by the take's first frame
constexpr double kDcStep = 1.0 / 512.0;
constexpr double kHalf = 0.5;        // the words of the outs
constexpr double kMostOff = 2.0 / 32768.0;
constexpr double kGainStep = 0.001;  // and of the wave's peak: the chip's gains are 16-bit words near their decibels
constexpr int kTypes = 4;

struct Way {
    bool effects;
    int type, gain;
    std::string name() const {
        return std::string(effects ? "Effects on" : "Effects off") + ", Type " + std::to_string(type) + ", Pre Gain " +
               std::to_string(gain);
    }
    int channels() const { return type == 0 ? 2 : 1; }
};

// The furthest channel `ch` of the wave is from the law's reading of the outs, the wave's frame 0 at the outs' `start`,
// the DC taken out from the outs' first; as soon as it is past `most`, that
double offAt(const juce::AudioBuffer<float>& wave, const std::vector<float>& outs, const Way& w, int ch, long start,
             double most) {
    static constexpr std::array<std::array<double, 2>, kTypes + 1> kShares {   // STEREO's two words, MIX, L, R
        { { 1.0, 0.0 }, { 0.0, 1.0 }, { 0.5, 0.5 }, { 1.0, 0.0 }, { 0.0, 1.0 } }
    };
    const auto& share = kShares[static_cast<size_t>(w.type == 0 ? ch : w.type + 1)];
    const double by = kHalf * std::pow(10.0, w.gain / 20.0);
    const long frames = std::min<long>(wave.getNumSamples(), static_cast<long>(outs.size() / 2) - start);
    double dc = 0.0, furthest = 0.0;
    for (long i = -start; i < frames && furthest <= most; ++i) {
        const auto at = 2 * static_cast<size_t>(i + start);
        const double v = outs[at] * share[0] + outs[at + 1] * share[1] - dc;
        dc += v * kDcStep;
        if (i >= 0) furthest = std::max(furthest, std::abs(v * by - wave.getSample(ch, static_cast<int>(i))));
    }
    return furthest;
}

// And at the place near frame `start` that fits best
double offAtBest(const juce::AudioBuffer<float>& wave, const std::vector<float>& outs, const Way& w, long start) {
    double best = 1e9;
    for (int lag = -kFurthestLag; lag <= kFurthestLag; ++lag) {
        double most = 0.0;
        for (int ch = 0; ch < wave.getNumChannels(); ++ch)
            most = std::max(most, offAt(wave, outs, w, ch, start + lag, best));
        best = std::min(best, most);
    }
    return best;
}

// The processors' blocks side by side: the samples in which the one that records differs from the one that doesn't, and
// while `keeping` the outs of a third, the same note with the Effects off: MAIN itself, the chip putting more after it
struct Trio {
    Rig r, plain, straight;
    int unlike = 0;
    long made = 0;
    std::vector<float> outs;
    long start = 0;   // the outs' frame at Start
    Trio(const juce::File& rom, bool effects) : r(rom, effects), plain(rom, effects), straight(rom, false) {}
    void noteOn() {
        for (Rig* each : { &r, &plain, &straight }) each->noteOn();
    }
    void block(bool keeping) {
        const auto a = r.block();
        const auto b = plain.block();
        const auto main = straight.block();
        made += r.made;
        for (int i = 0; i < kBlock; ++i) {
            for (int ch = 0; ch < 2; ++ch) unlike += !juce::exactlyEqual(a.getSample(ch, i), b.getSample(ch, i));
            if (keeping) outs.insert(outs.end(), { main.getSample(0, i), main.getSample(1, i) });
        }
    }
};

// Armed to stopped, beside a processor that plays the same note and records nothing
void takes(TestChecks& check, Trio& three, const Way& w) {
    PluginSampling& s = three.r.p.sampling();
    for (int b = 0; b < kLeadBlocks; ++b) three.block(true);
    s.arm();
    s.start();
    check(s.phase() == Phase::arming, w.name() + ": started before it was ready");
    int waits = 0;
    for (; waits < kMostArming && s.phase() == Phase::arming; ++waits) three.block(true);
    check(s.phase() == Phase::ready && waits > 1,
          w.name() + ": ready or not after " + std::to_string(waits) + " blocks");
    three.start = static_cast<long>(three.outs.size() / 2);
    s.start();
    for (int b = 0; b < kTakeBlocks; ++b) three.block(true);
    check(s.phase() == Phase::recording && s.meter(0) > 0.0f, w.name() + ": not recording, or no level shown");
    s.stop();
    three.block(true);
    check(s.phase() == Phase::done, w.name() + ": Stop didn't end it");
    for (int b = 0; b < kSettle; ++b) three.block(false);   // the routing gone again
    check(three.unlike == 0, w.name() + ": " + std::to_string(three.unlike) + " samples heard otherwise as it went");
    check(three.made == 0, w.name() + ": its blocks called the allocator " + std::to_string(three.made) + " times");
}

void records(TestChecks& check, const juce::File& rom, const juce::File& work, const Way& w) {
    Trio three(rom, w.effects);
    check(three.r.ready && three.plain.ready, w.name() + ": the ROM should load");
    PluginSampling& s = three.r.p.sampling();
    s.setType(w.type);
    s.setPreGain(w.gain);
    three.noteOn();
    takes(check, three, w);
    const double seconds = s.seconds();
    check(std::abs(seconds - kTakeBlocks * kBlock / kXtRate) < 0.012,
          w.name() + ": it lasts " + std::to_string(seconds));
    const juce::File folder = work.getChildFile("Law " + juce::String(w.type) + (w.effects ? " on" : " off"));
    folder.createDirectory();
    check(kept(s, folder, 1) == Phase::off, w.name() + ": not kept: " + three.r.p.getStatusText().toStdString());
    const juce::AudioBuffer<float> wave = readWav(folder.getChildFile("001 Resample.wav"));
    check(wave.getNumChannels() == w.channels() && std::abs(wave.getNumSamples() / kXtRate - seconds) < 1e-6,
          w.name() + ": the wave has " + std::to_string(wave.getNumChannels()) + " channels, " +
              std::to_string(wave.getNumSamples()) + " frames");
    if (wave.getNumSamples() == 0) return;
    const double off = offAtBest(wave, three.outs, w, three.start);
    const float peak = wave.getMagnitude(0, wave.getNumSamples());
    check(peak > 0.003f && off <= kMostOff + peak * kGainStep,
          w.name() + ": " + std::to_string(off * 32768.0) + " steps from the law, peak " + std::to_string(peak));
}

int run(const juce::File& rom, const juce::File& work) {
    TestChecks check { "sampling" };
    check(Allocations::watchHeap(), "the allocator's calls can't be counted");
    samplingKeeps(check, rom, work);   // first: it starts with no folder chosen
    samplingEnds(check, rom);
    for (const bool effects : { false, true })
        for (int type = 0; type < kTypes; ++type) records(check, rom, work, { effects, type, type % 2 ? 18 : 0 });
    Allocations::watchHeap(false);
    return check.summary();
}
} // namespace

int main(int argc, char** argv) {
    return testMain(argc, argv, "sampling", run);
}
