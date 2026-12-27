// What the XT's recorders write as keys and controllers come and steps go by (XtArpRecorder.h, v741;
// HARDWARE_FIRMWARE.md {#arp-record})
#include "XtArpRecorder.h"

namespace {
constexpr int kTie = 1;
constexpr int kBeatSteps = 4, kAccentSteps = 16;    // [FW 0x89302604] [FW 0x89302690] the click's, in steps
}

// Real Rec's note goes to the step playing, or once that is over kLateMs old, to the next; Step Rec's to the cursor
void XtArpRecorder::noteOn(int note, int velocity) {
    if (stepping()) ++held_;
    XtArpRecLine* const l = lineToWrite(note, false);
    if (!l) return;
    if (playing() && late()) {
        l->pending = velocity + 1;
        l->ends = false;
        return;
    }
    write(step(), *l, velocity + 1);
    l->began = step();
    layOut();
}

void XtArpRecorder::noteOff(int note) {
    XtArpRecLine* const l = lineFor(note, false);
    if (stepping()) {
        if (l) tieTo(*l, cursor_);
        if (--held_ == 0) forward();   // a key with no line for it too
        return;
    }
    if (!l) return;
    if (late()) {
        l->ends = true;
        return;
    }
    l->began = kNone;
    clearTies(*l, step());
    layOut();
}

void XtArpRecorder::controller(int number, int value) {
    XtArpRecLine* const l = lineToWrite(number, true);
    if (!l) return;
    write(step(), *l, value + 1);
    layOut();
}

void XtArpRecorder::forward() {
    if (stepping()) cursor_ = cursor_ >= end_ ? 0 : cursor_ + 1;
}

void XtArpRecorder::back() {
    if (stepping() && held_ == 0) cursor_ = cursor_ == 0 ? end_ : cursor_ - 1;
}

// A step's writes are laid out once it has played, so what is recorded is first heard on the next pass
void XtArpRecorder::tick(int32_t ticks) {
    ++now_;
    if (!playing()) return;
    player_.tick(ticks);
    const uint32_t before = changes_;
    for (const XtArpStep& s : player_.stepsBegun()) {
        if (!s.first) stepBegan(s.step);
        if (s.step % kBeatSteps == 0) metronome_.beat(s.step % kAccentSteps == 0);
        stepAt_ = now_;
    }
    player_.clearSteps();
    if (changes_ != before) layOut();
}

void XtArpRecorder::stepBegan(int step) {
    for (XtArpRecLine& l : lines_) lineStep(l, step);
}

// A line as a step begins: its held note tied through the step before, unless that was the note's own; then the note
// that waited for this step, and the end that did
void XtArpRecorder::lineStep(XtArpRecLine& l, int step) {
    if (l.began != kNone) {
        const int since = step - l.began;
        if (since == 0) l.began = kNone;             // held all the way round: it ties no further
        if (since != 1 && since != -end_) write(step > 0 ? step - 1 : end_, l, kTie);
    }
    if (l.pending != kNone) {
        write(step, l, l.pending);
        l.began = step;
        l.pending = kNone;
    }
    if (!l.ends) return;
    l.ends = false;
    l.began = kNone;
    clearTies(l, step);
}
