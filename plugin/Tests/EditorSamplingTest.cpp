// VSynthEmuEditorTest's checks of the SAMPLING page (EditorTest.h; v721): in each phase of a take the buttons that can be
// pressed and no other, the line and the time with it; Retry in Arm's place once a take is made; the bars moving while
// it listens; a folder that can't be written in said and the take left, the picker closed with none changing nothing,
// one that can keeping the take; Sampling Type and Pre Gain the recorder's, at rest while it records.  What is recorded
// is VSynthEmuSamplingTest's to check.
#include "EditorTest.h"
#include "TestControls.h"
#include "TestMidi.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiSamplingPage.h"
#include <chrono>
#include <string>
#include <thread>

namespace {
using Phase = PluginSampling::Phase;
constexpr int kBlock = 480, kMostArming = 200;
constexpr int kSteppedGain = 7;

struct Shown {
    Phase phase;
    const char* usable;   // the buttons that can be pressed, by their names, from the title line's right
    const char* line;     // what the line starts with
};
constexpr Shown kOff { Phase::off, "Arm", "Arm" }, kReady { Phase::ready, "Cancel Start", "Ready" },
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
    page.gain().setValue(kSteppedGain, juce::sendNotificationSync);
    check(s.preGain() == kSteppedGain && page.gain().getTextFromValue(kSteppedGain) == "+7 dB",
          "sampling: Pre Gain's knob isn't the recorder's: " + std::to_string(s.preGain()));
    for (int type = PluginSampling::kTypes - 1; type >= 0; --type) {
        page.types().onChange(type);
        page.refresh();
        check(s.type() == type, "sampling: Type " + std::to_string(type) + " isn't the recorder's");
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
    check(!page.types().isEnabled() && !page.gain().isEnabled(), "sampling: Type or Pre Gain can move as it records");
    const juce::Image moved = page.meter().createComponentSnapshot(page.meter().getLocalBounds());
    int unlike = 0;
    for (int x = 0; x < still.getWidth(); ++x) unlike += still.getPixelAt(x, 4) != moved.getPixelAt(x, 4);
    check(unlike > 0, "sampling: the bars don't move with the sound");
    press(page, SamplingPage::kStop);
    turn(p);
    shows(page, p, kDone, check);
    check(page.time().startsWith("0:01.") && page.types().isEnabled(),
          "sampling: a second's take says " + page.time().toStdString());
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

void samplingChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    auto* page = shownPage<SamplingPage>(ed, Blocks::kSamplingPage, check);
    if (page == nullptr) return;
    withParams(p, { { Params::kFxOn, 0.0f }, { Params::kOscType, 0.0f } }, [&] {
        p.prepareToPlay(44100.0, kBlock);
        playMessages(p, { juce::MidiMessage::noteOn(1, 60, 1.0f) }, kBlock);
        settingsKept(*page, p, check);
        takeShown(*page, p, check);
        folderAsked(*page, p, work, check);
        press(*page, SamplingPage::kArm);
        press(*page, SamplingPage::kCancel);
        shows(*page, p, kOff, check);
        playMessages(p, { juce::MidiMessage::noteOff(1, 60) }, kBlock);
    });
    ed.showPage(Blocks::kSynthPage);
}
