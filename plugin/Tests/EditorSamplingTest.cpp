// VSynthEmuEditorTest's checks of the SAMPLING page (EditorTest.h; v721): in each phase of a take the buttons that can be
// pressed and no other, the line and the time with it; Retry in Arm's place once a take is made; the bars moving while
// it listens; a folder that can't be written in said and the take left, the picker closed with none changing nothing,
// one that can keeping the take; the switches and knobs the recorder's, at rest while it records;
// LEVEL's wait and its mark (v722); the count-in and the METRONOME card's rows (v723); the PRE-EFFECT card's (v724).
// What is recorded is VSynthEmuSamplingTest's to check.
#include "EditorTest.h"
#include "TestControls.h"
#include "TestMidi.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiSamplingPage.h"
#include <chrono>
#include <cmath>
#include <initializer_list>
#include <string>
#include <thread>

namespace {
using Phase = PluginSampling::Phase;
constexpr int kBlock = 480, kMostArming = 200;

struct SetDial {
    PluginSampling::Setting setting;
    int to;
    const char* text;
};
constexpr SetDial kSetDials[] = {   // -24 dB [MAN] p. 104's third template, 32 [FW]
    { PluginSampling::kPreGain, 7, "+7 dB" },
    { PluginSampling::kLevel, 32, "-24.0 dB" },
    { PluginSampling::kPreTrigger, 0, "0 ms" },
    { PluginSampling::kBeats, 3, "3/4" },
    { PluginSampling::kUnit, 0, "/2" },
    { PluginSampling::kClickLevel, 90, "90" },
    { PluginSampling::kCompSustain, 100, "100" },
    { PluginSampling::kCompTone, 12, "+12" },
    { PluginSampling::kLimitThreshold, -20, "-20 dB" },
    { PluginSampling::kNoiseRelease, 5, "5" },
};
constexpr PluginSampling::Setting kSetSwitches[] = { PluginSampling::kSource, PluginSampling::kType,
                                                     PluginSampling::kTrigger, PluginSampling::kLimitRatio,
                                                     PluginSampling::kPreEffect, PluginSampling::kCountIn,
                                                     PluginSampling::kMetronome };

struct Shown {
    Phase phase;
    const char* usable;   // the buttons that can be pressed, by their names, from the title line's right
    const char* line;     // what the line starts with
};
constexpr Shown kOff { Phase::off, "Arm", "Arm" }, kReady { Phase::ready, "Cancel Start", "Ready" },
    kWaiting { Phase::waiting, "Cancel Start", "Waiting for a level" },
    kCounting { Phase::counting, "Cancel Start", "Counting in" },
    kRecording { Phase::recording, "Cancel Stop", "Recording" },
    kDone { Phase::done, "OK Cancel Preview Retry", "OK keeps" };

juce::String usableNames(SamplingPage& page) {
    juce::StringArray names;
    for (size_t b = 0; b < SamplingPage::kButtons; ++b) {
        juce::Button& button = page.button(static_cast<SamplingPage::Button>(b));
        if (button.isEnabled()) names.add(button.getButtonText());
    }
    return names.joinIntoString(" ");
}

void shows(SamplingPage& page, VSynthEmuProcessor& p, const Shown& want, TestChecks& check) {
    page.refresh();
    const juce::String names = usableNames(page);
    check(p.sampling().phase() == want.phase && names == want.usable && page.said().startsWith(want.line),
          "sampling: the page should offer " + std::string(want.usable) + ", offers " + names.toStdString() + ": " +
              page.said().toStdString());
}

void press(SamplingPage& page, SamplingPage::Button b) {
    page.button(b).onClick();
}

// A block as the host and the control thread give one
void turn(VSynthEmuProcessor& p) {
    p.fxTick();
    playMessages(p, {}, kBlock);
}

void untilReady(VSynthEmuProcessor& p) {
    for (int b = 0; b < kMostArming && p.sampling().phase() == Phase::arming; ++b) turn(p);
}

void settingsKept(SamplingPage& page, VSynthEmuProcessor& p, TestChecks& check) {
    PluginSampling& s = p.sampling();
    for (const SetDial& d : kSetDials) {
        juce::Slider& dial = page.dial(d.setting);
        dial.setValue(d.to, juce::sendNotificationSync);
        const juce::String text = dial.getTextFromValue(d.to);
        check(s.get(d.setting) == d.to && text == d.text, "sampling: " + std::string(d.text) + "'s knob says " +
                                                              text.toStdString() + ", the recorder has " +
                                                              std::to_string(s.get(d.setting)));
    }
    for (const PluginSampling::Setting w : kSetSwitches)
        for (int to = PluginSampling::range(w).most; to >= 0; --to) {
            page.choice(w).onChange(to);
            check(s.get(w) == to, "sampling: switch " + std::to_string(w) + " at " + std::to_string(to) +
                                              " isn't the recorder's");
        }
}

// The take of a held note, each phase as the page shows it; the page's picture in the last with a level
void takeShown(SamplingPage& page, VSynthEmuProcessor& p, TestChecks& check) {
    shows(page, p, kOff, check);
    check(page.time() == "0:00.0 of 5:00", "sampling: the time says " + page.time().toStdString());
    const juce::Image still = page.meter().createComponentSnapshot(page.meter().getLocalBounds());
    press(page, SamplingPage::kArm);
    untilReady(p);
    shows(page, p, kReady, check);
    press(page, SamplingPage::kStart);
    for (int b = 0; b < 100; ++b) turn(p);
    shows(page, p, kRecording, check);
    check(!page.choice(PluginSampling::kType).isEnabled() && !page.dial(PluginSampling::kPreGain).isEnabled(),
          "sampling: Type or Pre Gain can move as it records");
    const juce::Image moved = page.meter().createComponentSnapshot(page.meter().getLocalBounds());
    int unlike = 0;
    for (int x = 0; x < still.getWidth(); ++x) unlike += still.getPixelAt(x, 4) != moved.getPixelAt(x, 4);
    check(unlike > 0, "sampling: the bars don't move with the sound");
    press(page, SamplingPage::kStop);
    turn(p);
    shows(page, p, kDone, check);
    check(page.time().startsWith("0:01.") && page.choice(PluginSampling::kType).isEnabled(),
          "sampling: a second's take says " + page.time().toStdString());
}

// LEVEL's wait: marked on the bars at the knob's decibels, its knob live for it alone; the input, and none said; Start
// from the wait records; Cancel lets it go
void waitShown(SamplingPage& page, VSynthEmuProcessor& p, TestChecks& check) {
    const auto live = [&page] { return page.dial(PluginSampling::kLevel).isEnabled(); };
    page.refresh();
    check(!live() && !page.meter().marked(), "sampling: a level or its mark with no LEVEL to use it");
    page.choice(PluginSampling::kTrigger).onChange(static_cast<int>(XtSampler::Trigger::level));
    page.choice(PluginSampling::kSource).onChange(PluginSampling::kInput);
    const float mark = page.meter().marked().value_or(0.0f);
    check(live() && std::abs(mark + 23.625f) < 0.01f, "sampling: LEVEL's mark is at " + std::to_string(mark));
    press(page, SamplingPage::kArm);
    untilReady(p);
    page.refresh();
    check(page.said().startsWith("Ready. Play into"), "sampling: INPUT says " + page.said().toStdString());
    const auto was = p.getBusesLayout();
    auto off = was;
    off.inputBuses.getReference(0) = juce::AudioChannelSet::disabled();
    p.setBusesLayout(off);
    page.refresh();
    check(page.said().startsWith("The host gives"), "sampling: with no input it says " + page.said().toStdString());
    p.setBusesLayout(was);
    press(page, SamplingPage::kStart);
    turn(p);
    shows(page, p, kWaiting, check);
    check(!live(), "sampling: the level can move as it waits");
    press(page, SamplingPage::kStart);
    turn(p);
    shows(page, p, kRecording, check);
    press(page, SamplingPage::kCancel);
    page.choice(PluginSampling::kTrigger).onChange(0);
    page.choice(PluginSampling::kSource).onChange(PluginSampling::kResample);
}

// The METRONOME card (v723): its rows live for what uses them alone; a measure counted in said, and Start ending it
void countShown(SamplingPage& page, VSynthEmuProcessor& p, TestChecks& check) {
    const auto live = [&page, &check](bool on, bool counts, const std::string& when) {
        page.refresh();
        check(page.dial(PluginSampling::kUnit).isEnabled() == on &&
                  page.dial(PluginSampling::kClickLevel).isEnabled() == on &&
                  page.choice(PluginSampling::kCountIn).isEnabled() == counts,
              "sampling: the metronome's rows are live, or not, " + when);
    };
    live(false, false, "OFF");
    page.choice(PluginSampling::kMetronome).onChange(1);
    page.choice(PluginSampling::kCountIn).onChange(1);
    live(true, true, "at REC");
    page.choice(PluginSampling::kTrigger).onChange(static_cast<int>(XtSampler::Trigger::note));
    live(true, false, "with NOTE");
    page.choice(PluginSampling::kTrigger).onChange(0);
    press(page, SamplingPage::kArm);
    untilReady(p);
    press(page, SamplingPage::kStart);
    turn(p);
    shows(page, p, kCounting, check);
    live(false, false, "as it counts");
    press(page, SamplingPage::kStart);
    turn(p);
    shows(page, p, kRecording, check);
    press(page, SamplingPage::kCancel);
    page.choice(PluginSampling::kMetronome).onChange(0);
}

// The PRE-EFFECT card (v724): each type's knobs shown and no other's, the limiter's Ratio live for it alone, all of it
// at rest as a take is made; and every card within the page
struct PreEffectShows {
    int type;
    bool compressor, limiter, suppressor;
};
constexpr PreEffectShows kPreEffectShows[] = {
    { 1, true, false, true }, { 2, false, true, true }, { 3, false, false, true }, { 0, false, false, false }
};

void preEffectShown(SamplingPage& page, VSynthEmuProcessor& p, TestChecks& check) {
    const auto seen = [&page](std::initializer_list<PluginSampling::Setting> knobs, bool want, bool live = true) {
        for (const PluginSampling::Setting s : knobs) {
            const juce::Component* knob = page.dial(s).getParentComponent();
            const bool shown = knob->isVisible() && !knob->getBounds().isEmpty();
            if (shown != want || (want && knob->isEnabled() != live)) return false;
        }
        return true;
    };
    for (const PreEffectShows& want : kPreEffectShows) {
        page.choice(PluginSampling::kPreEffect).onChange(want.type);
        check(seen({ PluginSampling::kCompSustain, PluginSampling::kCompLevel }, want.compressor) &&
                  seen({ PluginSampling::kLimitThreshold, PluginSampling::kLimitLevel }, want.limiter) &&
                  seen({ PluginSampling::kNoiseThreshold, PluginSampling::kNoiseRelease }, want.suppressor) &&
                  page.choice(PluginSampling::kLimitRatio).isEnabled() == want.limiter,
              "sampling: PreEffect Type " + std::to_string(want.type) + " shows other knobs than its own");
    }
    const juce::Component* card = page.choice(PluginSampling::kMetronome).getParentComponent()->getParentComponent();
    check(page.getLocalBounds().contains(card->getBounds()), "sampling: the cards don't fit the page");
    page.choice(PluginSampling::kPreEffect).onChange(1);
    press(page, SamplingPage::kArm);
    untilReady(p);
    press(page, SamplingPage::kStart);
    turn(p);
    page.refresh();
    check(!page.choice(PluginSampling::kPreEffect).isEnabled() &&
              seen({ PluginSampling::kCompSustain }, true, false),
          "sampling: the pre-effect can move as it records");
    press(page, SamplingPage::kCancel);
    page.refresh();
}

void folderAsked(SamplingPage& page, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    check(page.folderShown().startsWith("Asked"), "sampling: a folder before one is chosen");
    page.folderChosen(juce::File(), true);
    shows(page, p, kDone, check);
    page.folderChosen(work.getChildFile("no such folder"), true);
    check(p.sampling().phase() == Phase::done && page.said().contains("can't be written in"),
          "sampling: a folder that won't do isn't said: " + page.said().toStdString());
    const juce::File folder = work.getChildFile("Sampled");
    folder.createDirectory();
    page.folderChosen(folder, true);
    for (int i = 0; i < 600 && p.sampling().phase() == Phase::keeping; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    shows(page, p, kOff, check);
    check(folder.getChildFile("001 Resample.wav").existsAsFile() && page.folderShown() == folder.getFullPathName(),
          "sampling: OK didn't keep it in the folder picked: " + page.folderShown().toStdString());
    check(p.getLoadedFileName(page.osc()).contains("Resample"), "sampling: it isn't loaded on the page's OSC");
}
} // namespace

// EditorSamplingTemplateTest.cpp: the page's templates (v725)
void samplingTemplateChecks(SamplingPage& page, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check);

void samplingChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    auto* page = shownPage<SamplingPage>(ed, Blocks::kSamplingPage, check);
    if (page == nullptr) return;
    withParams(p, { { Params::kFxOn, 0.0f }, { Params::kOscType, 0.0f } }, [&] {
        p.prepareToPlay(44100.0, kBlock);
        playMessages(p, { juce::MidiMessage::noteOn(1, 60, 1.0f) }, kBlock);
        settingsKept(*page, p, check);
        takeShown(*page, p, check);
        folderAsked(*page, p, work, check);
        waitShown(*page, p, check);
        countShown(*page, p, check);
        preEffectShown(*page, p, check);
        press(*page, SamplingPage::kArm);
        press(*page, SamplingPage::kCancel);
        shows(*page, p, kOff, check);
        samplingTemplateChecks(*page, p, work, check);
        playMessages(p, { juce::MidiMessage::noteOff(1, 60) }, kBlock);
    });
    ed.showPage(Blocks::kSynthPage);
}
