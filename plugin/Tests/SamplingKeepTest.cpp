// VSynthEmuSamplingTest's second part (SamplingRig.h; v721; research/VSYNTH_FEATURES_PLAN.md's d-32 and d-33):
// - Preview plays the take, stops when asked and ends with it;
// - with no folder chosen nothing is kept; with one that has gone since, the take stays and the status says so; in one
//   there the wave is written at the folder's next number, loaded on the OSC asked for, and the take is let go;
// - played back at its root by the OSC it is on, the wave is the take again;
// - Cancel and Retry leave no file;
// - the settings and the folder are the next processor's too;
// - and a take stops itself at five minutes.
#include "SamplingRig.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using namespace SamplingRig;
constexpr int kTakeBlocks = 30, kShortTake = 4, kRelease = 200;
constexpr int kFurthestLag = 300;    // frames from a note to its wave's start
constexpr size_t kAttack = 2000;     // of the wave, before what is compared
constexpr float kLite = 4.0f;        // Encode Type's
constexpr double kMostFar = -60.0;   // dB
constexpr int kLoadOn = 1;   // OSC 2, so OSC 1 can be seen left alone

double heard(Rig& r, int blocks) {
    double e = 0.0;
    for (int b = 0; b < blocks; ++b) e += r.block().getRMSLevel(0, 0, kBlock);
    return e;
}

void previews(TestChecks& check, Rig& r) {
    PluginSampling& s = r.p.sampling();
    r.noteOff();
    heard(r, kRelease);
    check(heard(r, 4) <= 0.0, "preview: not silent before it");
    s.play(true);
    check(heard(r, 8) > 0.0 && s.playing(), "preview: the take isn't heard");
    s.play(false);
    r.block();
    check(heard(r, 4) <= 0.0 && !s.playing(), "preview: not stopped");
    s.play(true);
    heard(r, kTakeBlocks - 4);
    check(s.playing(), "preview: ended before the take");
    heard(r, 8);
    check(heard(r, 4) <= 0.0 && !s.playing(), "preview: doesn't end with the take");
}

// The folders that can't take it: none, one never there, one that has gone since it was chosen
void refused(TestChecks& check, Rig& r, const juce::File& work) {
    PluginSampling& s = r.p.sampling();
    check(!s.keep(kLoadOn) && s.phase() == Phase::done, "keep: kept with no folder chosen");
    const juce::File gone = work.getChildFile("Gone");
    gone.createDirectory();
    check(!s.setFolder(work.getChildFile("Never")) && s.folder() == juce::File(), "keep: a folder not there is taken");
    check(s.setFolder(gone) && s.folder() == gone, "keep: a folder there isn't taken");
    gone.deleteRecursively();
    s.keep(kLoadOn);
    for (int i = 0; i < 100 && s.phase() == Phase::keeping; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    check(s.phase() == Phase::done && !gone.exists() && s.seconds() > 0.0,
          "keep: a folder that has gone should leave the take");
    check(r.p.getStatusText().isNotEmpty() && !r.p.getStatusText().contains("001"),
          "keep: and say so: " + r.p.getStatusText().toStdString());
}

// How far `heard` is from the wave's own samples at one level, in dB of them, at the lag that fits best
double farFrom(const std::vector<float>& own, const std::vector<float>& heard) {
    double best = 1.0;
    for (size_t lag = 0; lag < static_cast<size_t>(kFurthestLag); ++lag) {
        double both = 0.0, ownE = 0.0, heardE = 0.0;
        for (size_t i = kAttack; i + lag < heard.size() && i < own.size(); ++i) {
            both += static_cast<double>(own[i]) * heard[i + lag];
            ownE += static_cast<double>(own[i]) * own[i];
            heardE += static_cast<double>(heard[i + lag]) * heard[i + lag];
        }
        if (ownE > 0.0 && heardE > 0.0) best = std::min(best, 1.0 - both * both / (ownE * heardE));
    }
    return 10.0 * std::log10(std::max(best, 1e-12));
}

// The wave kept, played by the processor at its root with Vari off and the encode LITE: the take again
void playsBack(TestChecks& check, const juce::File& rom, const juce::File& file) {
    Rig r(rom, false);
    setParam(r.p, Params::kEncodeType, kLite);
    setParam(r.p, Params::kVari, 0.0f);
    setParam(r.p, Params::kOscType, 1.0f);   // PCM
    r.p.loadFile(file, 0);
    for (int i = 0; i < 600 && !r.p.getStatusText().contains("Encoded as"); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const int root = juce::roundToInt(paramValue(r.p, Params::kRootKey));
    const juce::AudioBuffer<float> wave = readWav(file);
    const std::vector<float> own(wave.getReadPointer(0), wave.getReadPointer(0) + wave.getNumSamples());
    std::vector<float> outs;
    const int blocks = wave.getNumSamples() / kBlock - 1;
    for (int b = 0; b < blocks; ++b) {
        const auto out = b == 0 ? r.block({ juce::MidiMessage::noteOn(1, root, 1.0f) }) : r.block();
        outs.insert(outs.end(), out.getReadPointer(0), out.getReadPointer(0) + kBlock);
    }
    const double off = farFrom(own, outs);
    std::printf("sampling: a take played back at its root (note %d) is %.1f dB from itself, %zu frames, %s\n", root,
                off, own.size(), r.p.getStatusText().toRawUTF8());
    check(off <= kMostFar, "played back: " + std::to_string(off) + " dB from the take, " +
                               r.p.getStatusText().toStdString());
}

// Each setting at its most, a new processor's too, and none past it; then each as it is at first
void settingsKept(TestChecks& check, PluginSampling& s, const juce::File& rom, const juce::File& folder) {
    const auto each = [](auto&& of) {
        for (size_t i = 0; i < PluginSampling::kSettings; ++i) {
            const auto setting = static_cast<PluginSampling::Setting>(i);
            of(setting, PluginSampling::range(setting));
        }
    };
    each([&](auto setting, const auto& range) { s.set(setting, range.most + 1); });
    Rig next(rom, false);
    const PluginSampling& its = next.p.sampling();
    each([&](auto setting, const auto& range) {
        check(its.get(setting) == range.most, "setting " + std::to_string(setting) + " isn't a new processor's: " +
                                                  std::to_string(its.get(setting)));
    });
    check(its.folder() == folder, "the folder isn't a new processor's");
    each([&](auto setting, const auto& range) { s.set(setting, range.first); });
}

void letGo(TestChecks& check, Rig& r, const juce::File& folder) {
    PluginSampling& s = r.p.sampling();
    const int files = folder.getNumberOfChildFiles(juce::File::findFiles);
    check(recorded(r, kShortTake), "cancel: no take");
    s.cancel();
    check(s.phase() == Phase::off && s.seconds() <= 0.0, "cancel: the take stays");
    check(recorded(r, kShortTake), "retry: no take");
    check(armed(r) && s.seconds() <= 0.0, "retry: not armed anew");
    s.cancel();
    r.block();
    check(s.phase() == Phase::off, "cancel: still armed");
    check(folder.getNumberOfChildFiles(juce::File::findFiles) == files, "cancel or retry left a file");
}
} // namespace

void samplingKeeps(TestChecks& check, const juce::File& rom, const juce::File& work) {
    Rig r(rom, false);
    PluginSampling& s = r.p.sampling();
    s.set(PluginSampling::kTrigger, 0);   // and every test's after: the template Resampl has NOTE
    s.set(PluginSampling::kType, 0);
    s.set(PluginSampling::kPreGain, 24);
    r.noteOn();
    check(recorded(r, kTakeBlocks), "keep: no take");
    previews(check, r);
    refused(check, r, work);

    const juce::File folder = work.getChildFile("Kept");
    folder.createDirectory();
    folder.getChildFile("007 before.wav").create();
    const double seconds = s.seconds();
    check(kept(s, folder, kLoadOn) == Phase::off, "keep: not kept: " + r.p.getStatusText().toStdString());
    const juce::AudioBuffer<float> wave = readWav(folder.getChildFile("008 Resample.wav"));
    check(wave.getNumChannels() == 2 && std::abs(wave.getNumSamples() / kXtRate - seconds) < 1e-6,
          "keep: at the next number is a wave of " + std::to_string(wave.getNumSamples()) + " frames");
    check(r.p.hasFileLoaded(kLoadOn) && !r.p.hasFileLoaded(0), "keep: not loaded on OSC 2 alone");
    check(r.p.getLoadedFileName(kLoadOn).contains("Resample"),
          "keep: loaded as " + r.p.getLoadedFileName(kLoadOn).toStdString());

    playsBack(check, rom, folder.getChildFile("008 Resample.wav"));

    letGo(check, r, folder);
    settingsKept(check, s, rom, folder);
}

// Silence, the voices idle, for five minutes and a little
void samplingEnds(TestChecks& check, const juce::File& rom) {
    Rig r(rom, false);
    PluginSampling& s = r.p.sampling();
    check(armed(r), "the end: not armed");
    s.start();
    const int most = static_cast<int>(PluginSampling::mostSeconds() * kXtRate / kBlock);
    heard(r, most - 2);
    check(s.phase() == Phase::recording, "the end: stopped early, at " + std::to_string(s.seconds()));
    heard(r, 6);
    check(s.phase() == Phase::done && std::abs(s.seconds() - PluginSampling::mostSeconds()) < 0.01,
          "the end: at " + std::to_string(s.seconds()));
}
