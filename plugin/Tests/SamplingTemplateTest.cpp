// VSynthEmuSamplingTest's part on the eight templates (v725; PluginSamplingTemplates.h, HARDWARE_FIRMWARE.md
// {#sampler-templates}):
// - before any ROM, stand-ins, which nothing keeps; with one, the XT's factory eight by their printed names and values
//   ([MAN] pp. 104-105), but for Metro Type, Resampl chosen;
// - each keeps what is set in it, its name cut to the XT's eight letters, and a new processor has all of it;
// - a project's file, written and read back: the eight again, what the plugin has no use for with them; what is no
//   project, the factory's, no file, a bad one and one cut short refused, and nothing changed by it;
// - chosen or replaced while a take is ready, the take is made again by it; not once it records.
#include "SamplingRig.h"
#include "../Source/PluginMode.h"
#include "../Source/PluginProject.h"
#include <algorithm>
#include <array>
#include <vector>

namespace {
using namespace SamplingRig;
using S = PluginSampling;
constexpr size_t kMic = 0, kCoaxial = 2, kResampl = 3, kComp = 4, kLimiter = 5;
constexpr std::array<const char*, kXtTemplates> kNames { "Mic", "Line", "Coaxial", "Resampl",
                                                         "Comp", "Limiter", "MIDI", "USB (XT)" };
constexpr int kSourceId = 0x4f9, kClockId = 0x50d, kUsbId = 0x510;

struct Holds {
    size_t in;
    S::Setting setting;
    int value;
};
constexpr Holds kHolds[] = {   // [MAN] pp. 104-105
    { kMic, S::kType, 1 },          { kMic, S::kSource, S::kInput },          { kMic, S::kTrigger, 0 },
    { kMic, S::kLevel, 64 },        { kMic, S::kCountIn, 1 },                 { kCoaxial, S::kTrigger, 2 },
    { kCoaxial, S::kLevel, 32 },    { kResampl, S::kSource, S::kResample },   { kResampl, S::kTrigger, 3 },
    { kComp, S::kPreEffect, 1 },    { kComp, S::kCompSustain, 64 },           { kComp, S::kCompAttack, 12 },
    { kLimiter, S::kPreEffect, 2 }, { kLimiter, S::kLimitThreshold, -36 },    { kLimiter, S::kLimitRelease, 80 },
    { kLimiter, S::kLimitRatio, 2 }
};

void standsIn(TestChecks& check) {
    VSynthEmuProcessor p;
    S& s = p.sampling();
    check(!s.readTemplates() && !s.templates().made() && s.get(S::kSource) == S::kResample,
          "templates: some before there is a ROM");
    for (size_t t = 0; t < kXtTemplates; ++t) {   // all eight: seven kept are none
        s.chooseTemplate(t);
        s.set(S::kPreGain, 9);
    }
    s.chooseTemplate(kResampl);
    VSynthEmuProcessor next;
    check(s.get(S::kPreGain) == 9 && next.sampling().get(S::kPreGain) == 0 && !next.sampling().templates().made(),
          "templates: a stand-in's value is kept");
    juce::String why;
    check(!s.factoryTemplates() && !s.saveTemplates(juce::File(), why) && why.contains("firmware"),
          "templates: the factory's, or a file of them, without a ROM");
}

void factoryEight(TestChecks& check, S& s) {
    check(s.readTemplates() && s.templates().chosen() == kResampl, "templates: not read, or not Resampl first");
    for (size_t t = 0; t < kXtTemplates; ++t) {
        s.chooseTemplate(t);
        check(s.templates().all()[t].name == kNames[t] && s.get(S::kMetronome) == 0,
              "templates: " + std::string(kNames[t]) + " is " + s.templates().all()[t].name + ", or clicks");
    }
    for (const Holds& h : kHolds) {
        s.chooseTemplate(h.in);
        check(s.get(h.setting) == h.value, "templates: " + std::string(kNames[h.in]) + "'s setting " +
                                               std::to_string(h.setting) + " is " + std::to_string(s.get(h.setting)));
    }
    check(s.readLevels() && s.shownLevel(64) == "-12.0" && s.shownLevel(32) == "-24.0" && s.shownLevel(0) == "-oo" &&
              s.shownLevel(127) == "0.0",
          "templates: Trigger Level 64 shows " + s.shownLevel(64));   // [MAN] p. 104's -12 and -24 dB
}

void keptEach(TestChecks& check, S& s) {
    s.chooseTemplate(kMic);
    s.set(S::kPreGain, 7);
    s.renameTemplate(juce::String::fromUTF8("Vo\xc3\xa9x take two"));
    s.chooseTemplate(kComp);
    check(s.get(S::kPreGain) == 0, "templates: one's gain is another's");
    s.set(S::kPreGain, -3);
    s.renameTemplate("  ");
    VSynthEmuProcessor next;
    S& its = next.sampling();
    check(its.templates().made() && its.templates().chosen() == kComp && its.get(S::kPreGain) == -3 &&
              its.templates().all()[kComp].name.empty(),
          "templates: a new processor hasn't the one chosen as it was set");
    its.chooseTemplate(kMic);
    check(its.get(S::kPreGain) == 7 && its.templates().all()[kMic].name == "Vox take",
          "templates: a new processor has " + its.templates().all()[kMic].name + " as Mic");
    s.chooseTemplate(kMic);
    check(s.get(S::kPreGain) == 7, "templates: the gain set in one is gone from it");
}

// An input the plugin hasn't stays in the template till another is chosen
void sources(TestChecks& check, S& s, const juce::File& project) {
    XtTemplates eight = s.templates().all();
    eight[kMic].at(kSourceId) = 1;
    eight[kMic].at(kClockId) = 1;
    eight[kMic].at(kUsbId) = 1;
    juce::String why;
    check(templatesInto(project, eight, why) && s.loadTemplates(project, why) && s.templates().all() == eight,
          "templates: a project's aren't the ones written: " + why.toStdString());
    s.chooseTemplate(kMic);
    const auto held = [&s] { return s.templates().at(kSourceId); };
    s.set(S::kSource, S::kInput);
    check(s.get(S::kSource) == S::kInput && held() == 1, "templates: OPTICAL isn't INPUT, or isn't left");
    s.set(S::kSource, S::kResample);
    check(held() == 3, "templates: RESAMPL is written as " + std::to_string(held()));
    s.set(S::kSource, S::kInput);
    check(held() == 0 && s.templates().at(kClockId) == 1 && s.templates().at(kUsbId) == 1,
          "templates: INPUT isn't ANALOG, or what the plugin doesn't use is lost");
}

void templateFiles(TestChecks& check, S& s, const juce::File& work) {
    const juce::File project = work.getChildFile("Templates.prj"), plain = work.getChildFile("Plain");
    const juce::File file = project.getChildFile(kXtTemplateFile);
    project.getChildFile("Wave").createDirectory();
    plain.createDirectory();
    const auto refused = [&](const juce::File& from, bool saving, const char* said, const std::string& what) {
        const XtTemplates before = s.templates().all();
        juce::String why;
        const bool done = saving ? s.saveTemplates(from, why) : s.loadTemplates(from, why);
        check(!done && why.contains(said) && s.templates().all() == before,
              "templates: " + what + ": " + why.toStdString());
    };
    refused(project, false, "has no V-Synth Template.s00", "a project with none, read");
    refused(plain, true, "isn't a V-Synth project", "a folder that is none, written");
    refused(factoryProject(PluginMode::vsynth), true, "read only", "the factory project, written");
    check(!plain.getChildFile(kXtTemplateFile).exists(), "templates: a file in a folder that is no project");
    sources(check, s, project);

    juce::String why;
    const XtTemplates saved = s.templates().all();
    check(s.saveTemplates(project, why) && s.factoryTemplates() && s.templates().all() != saved,
          "templates: not saved, or not the factory's after: " + why.toStdString());
    check(s.templates().all()[kMic].name == "Mic" && s.get(S::kMetronome) == 0, "templates: Factory leaves a name");
    check(s.loadTemplates(project, why) && s.templates().all() == saved, "templates: not the ones saved");
    VSynthEmuProcessor next;
    check(next.sampling().templates().all() == saved, "templates: a new processor hasn't the ones loaded");

    const auto whole = fileBytesOf(file).value_or(std::vector<uint8_t>(1));
    check(file.replaceWithData(whole.data(), whole.size() - 1), "templates: a short file isn't made");
    refused(project, false, "cut short", "a file cut short, read");
    check(file.replaceWithText(juce::String::repeatedString("not one ", 40)), "templates: a bad file isn't made");
    refused(project, false, "won't read", "a file of something else, read");
    s.factoryTemplates();
}
} // namespace

void samplingTemplates(TestChecks& check, const juce::File& rom, const juce::File& work) {
    standsIn(check);
    Rig r(rom, false);
    S& s = r.p.sampling();
    factoryEight(check, s);
    keptEach(check, s);
    templateFiles(check, s, work);
    s.chooseTemplate(kResampl);
}

void samplingTemplateTakes(TestChecks& check, const juce::File& rom, const juce::File& work) {
    constexpr int kBlocks = 30, kGain = 12;
    constexpr float kLeastLouder = 3.0f;   // 12 dB is 4 times
    const juce::File folder = work.getChildFile("ByTemplate"), project = work.getChildFile("Templates.prj");
    folder.createDirectory();
    {
        Rig r(rom, false);
        S& s = r.p.sampling();
        s.chooseTemplate(kMic);   // MIX
        s.set(S::kSource, S::kResample);
        s.set(S::kPreGain, kGain);
        s.chooseTemplate(kResampl);
        s.set(S::kType, 0);
        s.set(S::kPreGain, 0);
        r.noteOn();
        check(recorded(r, kBlocks) && kept(s, folder, 0) == Phase::off, "templates: no take by the first");
    }
    Rig r(rom, false);   // the note alone again, the wave kept on no OSC of its
    S& s = r.p.sampling();
    r.noteOn();
    check(armed(r), "templates: not ready by the first");
    s.chooseTemplate(kMic);
    check(s.phase() == Phase::arming, "templates: a take that was ready isn't made again by the one chosen");
    for (int b = 0; b < kMostArming && s.phase() == Phase::arming; ++b) r.block();
    s.start();
    for (int b = 0; b < kBlocks; ++b) r.block();
    s.chooseTemplate(kComp);
    juce::String why;
    check(s.templates().chosen() == kMic && !s.factoryTemplates() && !s.loadTemplates(project, why) &&
              why.contains("take"),
          "templates: another chosen, or all replaced, as it records");
    s.stop();
    r.block();
    check(kept(s, folder, 0) == Phase::off, "templates: no take by the second");
    const juce::AudioBuffer<float> first = readWav(folder.getChildFile("001 Resample.wav"));
    const juce::AudioBuffer<float> second = readWav(folder.getChildFile("002 Resample.wav"));
    const float quiet = first.getMagnitude(0, first.getNumSamples());
    const float loud = second.getMagnitude(0, second.getNumSamples());
    check(first.getNumChannels() == 2 && second.getNumChannels() == 1 && quiet > 0.0f && loud > kLeastLouder * quiet,
          "templates: STEREO at 0 dB then MIX at +12 made " + std::to_string(first.getNumChannels()) + " and " +
              std::to_string(second.getNumChannels()) + " channels, " + std::to_string(quiet) + " and " +
              std::to_string(loud));
    s.factoryTemplates();
    s.chooseTemplate(kResampl);
    s.set(S::kTrigger, 0);
}
