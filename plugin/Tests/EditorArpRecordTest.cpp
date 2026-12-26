// VSynthEmuEditorTest's check of the arpeggio pattern's recorder (EditorTest.h; v741): REAL REC, STEP REC and STOP on
// the PLAY page's card, notes played through processBlock.  Step Rec writes the session's pattern and the view's cursor
// follows it, by the arrow keys too; the pattern edited in the card meanwhile is recorded into; Real Rec records over
// the click; a second press while one records does nothing; the page left ends it, as Stop does, what was written kept;
// before the host's audio runs the bar says it waits.
#include "EditorTest.h"
#include "TestControls.h"
#include "../Source/PluginParamIds.h"
#include "../Source/UiArpPatternEdit.h"
#include "../Source/UiPlayPage.h"
#include <string>

namespace {
using Mode = XtArpRecording::Mode;
constexpr double kRate = 48000.0;
constexpr int kBlock = 480;                        // 10 ms
constexpr int kFirst = 60, kSecond = 67;
constexpr int kFullCell = 128, kTieCell = 1;

struct Recording {
    VSynthEmuProcessor& p;
    TestChecks& check;
    ArpPatternEditor& card;
    ArpRecordBar& bar;

    // Blocks of the host's, the first with a message, then the bar's own timer's tick
    void play(int blocks, const juce::MidiMessage* message = nullptr) {
        juce::AudioBuffer<float> buffer(2, kBlock);
        for (int b = 0; b < blocks; ++b) {
            juce::MidiBuffer midi;
            if (b == 0 && message) midi.addEvent(*message, 0);
            buffer.clear();
            p.processBlock(buffer, midi);
        }
        bar.follow();
    }
    void on(int note) {
        const auto m = juce::MidiMessage::noteOn(1, note, 1.0f);
        play(2, &m);
    }
    void off(int note) {
        const auto m = juce::MidiMessage::noteOff(1, note);
        play(2, &m);
    }
    void arrow(int key) {
        check(card.keyPressed(juce::KeyPress(key)), "Step Rec should take the arrow keys");
        play(2);
    }
    int cell(int step, int note) const {
        const XtArpPattern got = p.arpPattern();
        for (int l = 0; l < XtArpPattern::kLines; ++l)
            if (xtArpNoteOf(got, l) == note && got.cell[step][l] != 0) return got.cell[step][l];
        return 0;
    }
    void holds(int step, int note, int want, const std::string& what) const {
        const int got = cell(step, note);
        check(got == want, what + ": step " + std::to_string(step + 1) + " of note " + std::to_string(note) + " is " +
                               std::to_string(got) + ", not " + std::to_string(want));
    }
    void cursorAt(int step, const std::string& what) const {
        const int at = card.view().cursor().step;
        check(at == step, what + ": the cursor is on step " + std::to_string(at + 1));
    }
    void is(Mode m, const std::string& what) const {
        const bool recording = m != Mode::off;
        check(p.arpRecording().mode() == m && !p.arpRecording().waiting(), what + ": it is in another state");
        check(bar.following() == recording && bar.stop().isEnabled() == recording, what + ": the bar doesn't show it");
        check(bar.stepRec().getToggleState() == (m == Mode::step), what + ": STEP REC's light is wrong");
        check(bar.realRec().getToggleState() == (m == Mode::real), what + ": REAL REC's light is wrong");
        check(bar.forward().isEnabled() == (m == Mode::step), what + ": the cursor's buttons are wrong");
    }
    void cleared() const { p.setArpPattern(XtArpPattern {}); }
};

void stepByStep(Recording& r) {
    r.cleared();
    r.bar.stepRec().onClick();
    r.check(r.bar.says().getText().contains("Waiting"), "before a block runs the bar should say it waits");
    r.play(2);
    r.is(Mode::step, "STEP REC");
    r.on(kFirst);
    r.off(kFirst);
    r.cursorAt(1, "a key let go");
    r.on(kSecond);
    r.arrow(juce::KeyPress::rightKey);
    r.off(kSecond);
    r.holds(0, kFirst, kFullCell, "Step Rec");
    r.holds(1, kSecond, kFullCell, "Step Rec");
    r.holds(2, kSecond, kTieCell, "a key held over the right arrow");
    r.cursorAt(3, "and let go");
    r.arrow(juce::KeyPress::leftKey);
    r.cursorAt(2, "the left arrow");
    r.bar.forward().onClick();
    r.play(2);
    r.cursorAt(3, "the button >");
    r.check(!r.card.keyPressed(juce::KeyPress(juce::KeyPress::upKey)), "the up arrow isn't Step Rec's");
    r.bar.realRec().onClick();
    r.play(2);
    r.is(Mode::step, "REAL REC pressed meanwhile");
}

// The card's own INIT while it records: the next key is written into what it left
void editedMeanwhile(Recording& r) {
    r.card.init().onClick();
    r.play(2);
    r.check(r.p.arpPattern() == xtArpInitPattern(), "INIT while recording isn't the session's pattern");
    r.on(kSecond);
    r.off(kSecond);
    r.holds(3, kSecond, kFullCell, "after INIT");
    r.holds(9, kFirst, xtArpInitPattern().cell[9][0], "INIT's own line");
    r.bar.stop().onClick();
    r.play(2);
    r.is(Mode::off, "STOP");
    r.check(r.bar.says().getText().isEmpty(), "stopped, the bar should say nothing");
    r.check(!r.card.keyPressed(juce::KeyPress(juce::KeyPress::rightKey)), "stopped, the arrow keys aren't its");
}

void inTime(Recording& r, SynthEditor& ed) {
    r.cleared();
    r.bar.realRec().onClick();
    r.play(2);
    r.is(Mode::real, "REAL REC");
    r.on(kFirst);
    r.play(20);
    r.off(kFirst);
    r.play(20);
    int written = 0;
    for (int s = 0; s < XtArpPattern::kSteps; ++s) written += r.cell(s, kFirst) == kFullCell ? 1 : 0;
    r.check(written == 1, "Real Rec wrote the key " + std::to_string(written) + " times");
    const XtArpPattern kept = r.p.arpPattern();
    ed.showPage(Blocks::kPlayPage + 1);
    r.play(2);   // its tick asks for the end
    r.play(2);   // and the next sees it
    r.is(Mode::off, "its page left");
    r.check(r.p.arpPattern() == kept, "the page left, what was recorded should stay");
    ed.showPage(Blocks::kPlayPage);
}
} // namespace

void recorderChecks(LayoutCheck& l, SynthEditor& ed, VSynthEmuProcessor& p, TestChecks& check) {
    auto* page = shownPage<PlayPage>(ed, Blocks::kPlayPage, check);
    ArpPatternEditor* card = page ? page->patternEditor() : nullptr;
    if (card == nullptr) return;
    const XtArpPattern before = p.arpPattern();
    const bool shown = ed.isVisible();
    ed.setVisible(true);   // no window in a test: the bar ends a recording it isn't drawn for
    p.prepareToPlay(kRate, kBlock);
    Recording r { p, check, *card, card->record() };
    r.is(Mode::off, "before any press");
    stepByStep(r);
    l.check("the PLAY page, recording");
    editedMeanwhile(r);
    inTime(r, ed);
    p.setArpPattern(before);
    ed.setVisible(shown);
}
