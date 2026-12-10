// VSynthEmuEditorTest's checks of the WAVE page's NEXT NOTE (EditorTest.h; v690, the user's UI list for the next
// release, 2026-12-08: "return to zero or event forward/back when editing events in step or event mode"). On the
// BACKING notes wave (writeNotes) in STEP, each button and then a note: forward, the note in step 2; Current in step 4
// and Current, step 4; First, step 1; back from step 1, the last; the line saying the step each time. In EVENT, the
// line naming the key for Current's step, and that key's note playing it. In RETRIGGER, the buttons greyed and the line
// saying why. A note's step is where it plays (XtSynthView::frame, the playhead), inside that step's frames.
#include "TestMidi.h"
#include "WavePageTest.h"
#include <string>

namespace {

using namespace WavePageTest;
constexpr float kBacking = 2.0f, kDepth = 100.0f;                  // Encode Type's choice, and its depth
constexpr float kRetrigger = 0.0f, kStep = 2.0f, kEvent = 3.0f;    // Playback Mode's choices [FW]
constexpr int kKey = 60, kHeld = 2, kEnded = 400;                   // blocks held before the look, and to end the note
constexpr int kCurrentStep = 3, kEventStep = 2;

// The step a held note of `key` plays, by its place on the wave; -1 for none. The note ended after
int playedStep(WavePage& page, VSynthEmuProcessor& p, int key) {
    holdBlocks(p, { juce::MidiMessage::noteOn(1, key, (juce::uint8)100) }, kHeld);
    page.refresh();
    const long at = page.view(0).playing();
    holdBlocks(p, { juce::MidiMessage::noteOff(1, key) }, kEnded);
    return at < 0 ? -1 : page.nextNote(0).stepOf(at);
}

// A button pressed, a block for its ask to reach the synth, and the page refreshed
void pressed(WavePage& page, VSynthEmuProcessor& p, NextEvent::Button b) {
    page.nextNote(0).button(b).onClick();
    playMessages(p, {});
    page.refresh();
}

// Each STEP button, then a note in the step it asked for, the line saying it first
void stepButtons(WavePage& page, VSynthEmuProcessor& p, TestChecks& check) {
    NextEvent& next = page.nextNote(0);
    const int n = next.steps();
    const auto plays = [&](int step) {
        return next.said() == "Plays step " + juce::String(step + 1) + " of " + juce::String(n);
    };
    pressed(page, p, NextEvent::kFirst);
    pressed(page, p, NextEvent::kForward);
    check(plays(1) && playedStep(page, p, kKey) == 1, "next: forward from step 1, the note not in step 2");
    const std::vector<long>& bounds = page.view(0).steps();
    page.view(0).setCurrent((bounds[kCurrentStep] + bounds[kCurrentStep + 1]) / 2);
    pressed(page, p, NextEvent::kCurrent);
    check(plays(kCurrentStep) && playedStep(page, p, kKey) == kCurrentStep, "next: Current, the note not in its step");
    pressed(page, p, NextEvent::kFirst);
    check(plays(0) && playedStep(page, p, kKey) == 0, "next: First, the note not in step 1");
    pressed(page, p, NextEvent::kFirst);
    pressed(page, p, NextEvent::kBack);
    check(plays(n - 1) && playedStep(page, p, kKey) == n - 1, "next: back from step 1, the note not in the last");
}

} // namespace

void WavePageTest::onNotesWave(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, const NotesCase& c,
                               TestChecks& check, const std::function<void(WavePage&)>& checks) {
    auto* page = shownPage<WavePage>(ed, Blocks::kWavePage, check);
    if (page == nullptr) return;
    page->showOsc(0);
    const juce::String osc2 = Params::oscId(1, Params::kOscSwitch);
    const float osc2Was = paramValue(p, osc2);
    setParam(p, osc2, 0.0f);
    setParam(p, Params::kStartOffset, 0.0f);
    setParam(p, Params::kVari, 1.0f);
    setParam(p, Params::kEncodeDepth, kDepth);
    setParam(p, Params::kEncodeType, kBacking);
    setParam(p, Params::kPlaybackMode, c.mode);
    p.loadFile(writeNotes(folder), 0);
    check(comesToSay(p, "Encoded as BACKING"), c.who + ": the wave isn't BACKING: " + p.getStatusText().toStdString());
    const bool stepped = waitFor([&] {
        page->refresh();
        return page->nextNote(0).steps() >= kFewestSteps;
    });
    check(stepped, c.who + ": the BACKING wave has " + std::to_string(page->nextNote(0).steps()) + " steps");
    if (stepped) checks(*page);
    toDefaults(p, { Params::kEncodeType, Params::kEncodeDepth, Params::kPlaybackMode });   // as the checks after find them
    setParam(p, osc2, osc2Was);
}

void waveStepChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& folder, TestChecks& check) {
    onNotesWave(ed, p, folder, { kStep, "next" }, check, [&](WavePage& page) {
        stepButtons(page, p, check);
        setParam(p, Params::kPlaybackMode, kEvent);
        const std::vector<long>& bounds = page.view(0).steps();
        page.view(0).setCurrent((bounds[kEventStep] + bounds[kEventStep + 1]) / 2);
        page.refresh();
        const int key = kKey + kEventStep;
        const juce::String said = page.nextNote(0).said();
        check(said == "Current's step on " + juce::MidiMessage::getMidiNoteName(key, true, true, 4)
                  && playedStep(page, p, key) == kEventStep,
              "next: in EVENT, Current's step's key not named, or not playing it: " + said.toStdString());
        setParam(p, Params::kPlaybackMode, kRetrigger);
        page.refresh();
        check(!page.nextNote(0).button(NextEvent::kForward).isEnabled() && page.nextNote(0).said().contains("STEP"),
              "next: in RETRIGGER, the buttons usable or the line not saying why");
    });
}
