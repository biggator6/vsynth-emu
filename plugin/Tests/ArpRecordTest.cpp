// VSynthEmuArpTest's second part (v741; HARDWARE_FIRMWARE.md {#arp-record}): Real Rec and Step Rec in XtSynth, asked for
// and read back as the page does (XtArpRecording).  What each writes is held to the firmware by xt_arp; here:
// - Real Rec at 90 and 140 BPM: the click on each beat of the tempo, none after Stop; keys and a controller played
//   between known steps land on the steps the manual's rules give them, a second pass adds to the first, and a third,
//   no key touched, plays the notes;
// - Step Rec: a key a step, a key tied over a step by the cursor, a chord, a rest, a controller, silent with no key down;
// - the arpeggio, switched on, is still while either records and steps again after; a pattern put in meanwhile is
//   recorded into; All Notes Off ends it; and a recording's blocks call the allocator no time.
#include "ArpRecordTest.h"
#include "TestAllocations.h"
#include "TestOnsets.h"
#include "TestSynth.h"
#include "../Source/XtArpPatternEdit.h"
#include "../Source/XtMetronomeSound.h"
#include <cmath>
#include <string>
#include <vector>

namespace {
using Mode = XtArpRecording::Mode;
constexpr double kRate = 44100.0;
constexpr int kFrame = 44;                         // 1 ms
constexpr double kFrameMs = 1000.0 * kFrame / kRate;
constexpr int kSteps = 8, kStepsABeat = 4;         // two beats of 16ths
constexpr double kClickSlackMs = 6.0;              // the clicks' own rise, and the clock's millisecond
constexpr double kFirstTicks = 15.0, kTicksPerQuarter = 480.0;   // [FW 0x89302570] the first step's delay
constexpr int kLow = 48, kMiddle = 64, kHigh = 79, kCutoff = 74;
constexpr float kFullVelocity = 1.0f;
constexpr int kFullCell = 128, kTieCell = 1;

struct Take {
    TestChecks& check;
    std::string name;
    std::unique_ptr<XtSynth> synth;
    double stepMs;
    std::vector<float> rms {};
    long made = 0;

    Take(TestChecks& c, const std::string& what, int bpm, bool arpOn = false)
        : check(c), name(what + " at " + std::to_string(bpm)), stepMs(60000.0 / bpm / kStepsABeat) {
        XtSynth::Controls ctl;
        ctl.oscType = 0;                           // the analog oscillator: it plays with no wave
        ctl.attack = 0;
        ctl.release = 0;
        ctl.patchTempo = bpm * 10;
        ctl.arp.on = arpOn;
        ctl.arp.endPoint = kSteps - 1;
        xtArpClearAll(ctl.arpPattern);
        synth = synthOn(kRate, ctl);
    }
    XtArpRecording& rec() const { return synth->recording(); }
    void begin(Mode m, const juce::File& rom) {
        rec().ask(m, XtMetronomeSound::load(rom.getFullPathName().toStdString()));
        check(rec().waiting() && rec().mode() == m, name + ": asked, it should say so");
        frame();
        check(!rec().waiting() && rec().mode() == m, name + ": a block on, it should record");
        rms.clear();
    }
    void frame() {
        float l[kFrame], r[kFrame];
        Allocations::takeHeap();
        {
            const CountingAllocations counting;
            synth->render(l, r, kFrame);
        }
        made += Allocations::takeHeap();
        rms.push_back(frameRms(l, r, kFrame));
    }
    void until(double step) {
        while (static_cast<double>(rms.size()) * kFrameMs < step * stepMs) frame();
    }
    void ms(int n) {
        for (int i = 0; i < n; ++i) frame();
    }
    void key(int note) {
        synth->noteOn(note, kFullVelocity);
        ms(3);
        synth->noteOff(note);
        ms(3);
    }
    void stopped() {
        rec().ask(Mode::off);
        frame();
        check(rec().mode() == Mode::off, name + ": Stop should end it");
        check(made == 0, name + ": its blocks called the allocator " + std::to_string(made) + " times");
    }
    // The line of a note or a controller holds these cells
    void line(int number, bool ctrl, const std::vector<int>& want) const {
        XtArpPattern p;
        check(rec().read(p), name + ": the pattern should be there to read");
        std::string got;
        for (int l = 0; l < XtArpPattern::kLines; ++l) {
            if (xtArpNoteOf(p, l) != number || xtArpIsCtrl(p, l) != ctrl) continue;
            bool same = true;
            got += " [";
            for (int s = 0; s < XtArpPattern::kSteps; ++s) {
                const int cell = p.cell[s][l];
                same = same && cell == (s < static_cast<int>(want.size()) ? want[static_cast<size_t>(s)] : 0);
                if (s < kSteps) got += " " + std::to_string(cell);
            }
            got += " ]";
            if (same) return;
        }
        check(false, name + ": number " + std::to_string(number) + "'s line isn't what was played:" + got);
    }
    void lines(int want) const {
        XtArpPattern p;
        rec().read(p);
        int used = 0;
        for (int l = 0; l < XtArpPattern::kLines; ++l) {
            bool any = false;
            for (int s = 0; s < XtArpPattern::kSteps; ++s) any = any || p.cell[s][l] != 0;
            used += any ? 1 : 0;
        }
        check(used == want, name + ": " + std::to_string(used) + " lines written, not " + std::to_string(want));
    }
    float loudest(double from, double to) const {
        float most = 0.0f;
        for (size_t i = 0; i < rms.size(); ++i) {
            const double at = static_cast<double>(i) * kFrameMs / stepMs;
            if (at >= from && at < to) most = std::max(most, rms[i]);
        }
        return most;
    }
};

void clicks(TestChecks& check, const juce::File& rom, int bpm) {
    Take t(check, "Real Rec's click", bpm);
    t.begin(Mode::real, rom);
    constexpr int kBeats = 6;
    t.until(kBeats * kStepsABeat - 1);
    const std::vector<double> at = onsetsMs(t.rms, kFrameMs);
    const double beat = kStepsABeat * t.stepMs;
    check(at.size() == kBeats, t.name + ": a click a beat, heard at" + said(at));
    for (size_t i = 0; i < at.size(); ++i) {
        const double due = i == 0 ? beat * kFirstTicks / kTicksPerQuarter : static_cast<double>(i) * beat;
        const std::string when = std::to_string(at[i]) + ", due " + std::to_string(due);
        check(std::fabs(at[i] - due) <= kClickSlackMs, t.name + ": click " + std::to_string(i) + " at " + when);
    }
    t.stopped();
    t.rms.clear();
    t.until(2 * kStepsABeat);
    check(t.loudest(0, 2 * kStepsABeat) == 0.0f, t.name + ": it is heard after Stop");
}

void realRec(TestChecks& check, const juce::File& rom, int bpm) {
    Take t(check, "Real Rec", bpm, true);
    t.begin(Mode::real, rom);
    t.until(1.5);
    t.synth->controller(kCutoff, 90);
    t.until(2.05);
    t.synth->noteOn(kLow, kFullVelocity);            // as the step begins: its own, tied over the next
    t.until(3.5);
    t.synth->noteOff(kLow);
    t.until(5.6);
    t.synth->noteOn(kMiddle, kFullVelocity);         // late in a step: the next's
    t.until(6.06);
    t.synth->noteOff(kMiddle);
    t.until(kSteps + 4.05);
    t.synth->noteOn(kHigh, kFullVelocity);           // the second pass
    t.until(kSteps + 4.5);
    t.synth->noteOff(kHigh);
    t.until(3 * kSteps);
    t.line(kCutoff, true, { 0, 91 });
    t.line(kLow, false, { 0, 0, kFullCell, kTieCell });
    t.line(kMiddle, false, { 0, 0, 0, 0, 0, 0, kFullCell });
    t.line(kHigh, false, { 0, 0, 0, 0, kFullCell });
    const float played = t.loudest(2 * kSteps + 2.2, 2 * kSteps + 3.0);
    check(played > 0.01f, t.name + ": the third pass should play the first's note");
    t.stopped();
}

void stepRec(TestChecks& check, const juce::File& rom) {
    Take t(check, "Step Rec", 120, true);
    t.begin(Mode::step, rom);
    for (const int unrecorded : { 0, 32, 123 }) t.synth->controller(unrecorded, 0);   // banks, a mode message
    t.synth->noteOn(kLow, kFullVelocity);
    t.synth->noteOn(kLow, 0.5f);   // a key already down isn't recorded again
    t.ms(2);
    t.synth->noteOff(kLow);
    t.synth->noteOff(kLow);   // the part counts a key's presses, and stops at the last release
    t.ms(2);
    check(t.rec().step() == 1, t.name + ": a key let go should move it on a step");
    t.synth->noteOn(kMiddle, kFullVelocity);
    t.ms(2);
    t.rec().move(1);
    t.ms(2);
    t.synth->noteOff(kMiddle);
    t.ms(2);
    t.synth->noteOn(kLow, kFullVelocity);
    t.key(kHigh);
    t.synth->controller(kCutoff, 10);
    t.synth->noteOff(kLow);
    t.ms(2);
    t.rec().move(1);
    t.ms(2);
    t.key(kHigh);
    t.line(kLow, false, { kFullCell, 0, 0, kFullCell });
    t.line(kMiddle, false, { 0, kFullCell, kTieCell });
    t.line(kHigh, false, { 0, 0, 0, kFullCell, 0, kFullCell });
    t.line(kCutoff, true, { 0, 0, 0, 11 });
    t.lines(4);
    t.rec().move(-1);
    t.ms(2);
    check(t.rec().step() == 5, t.name + ": back should be a step back, not " + std::to_string(t.rec().step()));
    t.ms(100);
    t.rms.clear();
    t.ms(500);
    check(t.loudest(0, 2 * kSteps) == 0.0f, t.name + ": it should be silent with no key down");
    t.rms.clear();
    t.synth->noteOn(kHigh, kFullVelocity);
    t.ms(800);
    const auto heard = onsetsMs(t.rms, kFrameMs);   // the part's, not the arpeggio's
    check(heard.size() == 1, t.name + ": a held key should sound once, heard at" + said(heard));
    t.synth->noteOff(kHigh);
    t.ms(2);
    t.stopped();
}

// A pattern edited meanwhile, then All Notes Off; and the arpeggio stepping again on the keys pressed after
void around(TestChecks& check, const juce::File& rom) {
    Take t(check, "Step Rec, edited,", 120, true);
    t.begin(Mode::step, rom);
    t.key(kLow);
    XtArpPattern p;
    check(t.rec().read(p), t.name + ": the pattern should be there to read");
    xtArpSetCell(p, { 0, 7 }, 50);
    t.rec().put(p);
    XtArpPattern stale;
    check(!t.rec().read(stale), t.name + ": a pattern not taken yet should hide the one before it");
    t.ms(2);
    t.key(kHigh);
    t.line(kLow, false, { kFullCell, 0, 0, 0, 0, 0, 0, 50 });
    t.line(kHigh, false, { 0, kFullCell });
    XtSynth::Controls shorter;
    shorter.oscType = 0;
    shorter.arp.endPoint = 2;
    t.synth->setControls(shorter);
    t.ms(2);
    t.key(kHigh);
    check(t.rec().step() == 0, t.name + ": End Point moved to 3, the cursor should go round after it");
    t.synth->allNotesOff();
    check(t.rec().mode() == Mode::off, t.name + ": All Notes Off should end it");
    XtSynth::Controls ctl;
    ctl.oscType = 0;
    ctl.arp.on = true;
    ctl.arp.grid = 0;
    ctl.arpPattern = xtArpInitPattern();
    t.synth->setControls(ctl);
    t.ms(100);
    t.rms.clear();
    t.synth->noteOn(kMiddle, kFullVelocity);
    t.ms(1400);
    const auto at = onsetsMs(t.rms, kFrameMs);
    check(at.size() == 3, t.name + ": the arpeggio should step again after, heard at" + said(at));
}
} // namespace

void arpRecordChecks(TestChecks& check, const juce::File& rom) {
    for (const int bpm : { 90, 140 }) {
        clicks(check, rom, bpm);
        realRec(check, rom, bpm);
    }
    stepRec(check, rom);
    around(check, rom);
}
