// The arpeggio pattern card's recorder (UiArpRecord.h; v741)
#include "UiArpRecord.h"
#include "UiLook.h"
#include "UiShowingTimer.h"

namespace {
using Mode = XtArpRecording::Mode;
constexpr int kFollowHz = 30;
constexpr int kRecW = 76, kStopW = 52, kStepW = 30, kGap = 4, kGroupGap = 14;

juce::String saysOf(const XtArpRecording& rec) {
    if (rec.waiting()) return "Waiting for the host's audio";
    const juce::String step(rec.step() + 1);
    const Mode m = rec.mode();
    if (m == Mode::real) return "Recording: play along with the click";
    return m == Mode::step ? "Step " + step + ": play it; hold and press > to tie" : juce::String();
}
}

ArpRecordBar::ArpRecordBar(VSynthEmuProcessor& p, ArpPatternView& view) : p_(p), view_(view) {
    own(real_, "Record what is played, pass after pass, in time with the metronome. Set Grid and End Point first",
        [this] { record(Mode::real); });
    own(step_, "Record a step at a time: each key or chord let go moves on a step. Set End Point first",
        [this] { record(Mode::step); });
    own(stop_, "End the recording", [this] { end(); });
    own(back_, "Step Rec's cursor back a step", [this] { p_.arpRecording().move(-1); });
    own(forward_, "Step Rec's cursor on a step: a held key is tied over it, no key leaves a rest",
        [this] { p_.arpRecording().move(1); });
    Look::setTextLook(says_, Look::sans(12.0f), Look::muted, juce::Justification::centredLeft);
    addAndMakeVisible(says_);
    show();
}

// The editor closed: the recording ends, and what is written of it stays in the session
ArpRecordBar::~ArpRecordBar() {
    if (!isTimerRunning()) return;
    exchange();
    end();
}

void ArpRecordBar::own(juce::TextButton& b, const juce::String& tip, std::function<void()> press) {
    b.getProperties().set(Look::editorsOwn, true);
    b.setTooltip(tip);
    b.onClick = std::move(press);
    addAndMakeVisible(b);
}

// From the stopped state alone, as the screen's buttons act
void ArpRecordBar::record(Mode m) {
    if (isTimerRunning()) return;
    handed_ = p_.arpPattern();
    p_.arpRecording().ask(m, m == Mode::real ? p_.sampling().metronomeSound() : nullptr);
    startTimerHz(kFollowHz);
    show();
}

void ArpRecordBar::end() {
    if (!isTimerRunning()) return;
    p_.arpRecording().ask(Mode::off);
    show();
}

bool ArpRecordBar::cursorKey(const juce::KeyPress& k) {
    const bool right = k.isKeyCode(juce::KeyPress::rightKey);
    if (p_.arpRecording().mode() != Mode::step) return false;
    if (!right && !k.isKeyCode(juce::KeyPress::leftKey)) return false;
    p_.arpRecording().move(right ? 1 : -1);
    return true;
}

// The session's pattern to the recorder where something else changed it, else the recorder's to the session
void ArpRecordBar::exchange() {
    XtArpRecording& rec = p_.arpRecording();
    const XtArpPattern now = p_.arpPattern();
    if (!(now == handed_)) {
        handed_ = now;
        rec.put(now);
        return;
    }
    const uint32_t changes = rec.changes();
    XtArpPattern recorded;
    if (changes == seen_ || rec.waiting() || !rec.read(recorded)) return;
    seen_ = changes;
    if (recorded == handed_) return;
    handed_ = recorded;
    view_.edit([&recorded](XtArpPattern& p) { p = recorded; });
}

void ArpRecordBar::follow() {
    const XtArpRecording& rec = p_.arpRecording();
    if (!ShowingTimer::drawn(*this) && rec.mode() != Mode::off) end();   // its page left
    // Read before what it wrote last, which is shown first
    const bool ended = !rec.waiting() && rec.mode() == Mode::off;
    exchange();
    const int step = rec.step();
    if (!ended && !rec.waiting() && step != view_.cursor().step) view_.setCursor({ view_.cursor().line, step });
    if (ended) stopTimer();
    show();
}

void ArpRecordBar::show() {
    const XtArpRecording& rec = p_.arpRecording();
    const Mode m = isTimerRunning() ? rec.mode() : Mode::off;
    const bool idle = !isTimerRunning();
    real_.setToggleState(m == Mode::real, juce::dontSendNotification);
    step_.setToggleState(m == Mode::step, juce::dontSendNotification);
    real_.setEnabled(idle || m == Mode::real);
    step_.setEnabled(idle || m == Mode::step);
    stop_.setEnabled(!idle);
    back_.setEnabled(m == Mode::step);
    forward_.setEnabled(m == Mode::step);
    says_.setText(idle ? juce::String() : saysOf(rec), juce::dontSendNotification);
}

void ArpRecordBar::resized() {
    auto r = getLocalBounds();
    const std::pair<juce::TextButton*, int> row[] = { { &real_, kRecW }, { &step_, kRecW }, { &stop_, kStopW },
                                                      { &back_, kStepW }, { &forward_, kStepW } };
    for (const auto& [button, width] : row) {
        button->setBounds(r.removeFromLeft(width));
        r.removeFromLeft(kGap);
    }
    r.removeFromLeft(kGroupGap);
    says_.setBounds(r);
}
