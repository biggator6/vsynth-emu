// XtSynth's arpeggiator (v189): the router in front of the part's notes, and the arpeggio stepping on the tempo clock's
// ticks each ms.  With its Switch on, played keys go to the arpeggio and not to the part (0x89307c80, the router's arpeggio
// mode), and what it sends reaches the part as played notes do (tgNoteOn, tgNoteOff, tgController).  The host's notes are
// the XT's own keys here, as with Remote Keyboard Switch on (ID 0x9b; the user's MIDI IN reaches the arpeggio only so).
// HARDWARE_FIRMWARE.md, "The arpeggiator in XtSynth".
// While a recording is on (v741; XtArpRecording.h) the keys and controllers go to it and to the part, whatever
// the Switch, and Real Rec's own arpeggio plays in place of this one [FW 0x8930d970].
#include "XtSynth.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace {
constexpr int kHoldPedal = 64;
constexpr float kVelocityFull = 127.0f;
constexpr uint8_t kKind = 0xf0, kNoteOn = 0x90, kNoteOff = 0x80, kControl = 0xb0;
constexpr uint32_t kBlockMsByRate = 32 * 1000, kRate = 44100;   // a block's 32 frames as ms × 44100, as msDue counts them

int velocityOf(float v) {
    return (int)std::lround(std::clamp(v, 0.0f, 1.0f) * kVelocityFull);
}

void clearKeys(uint16_t (&map)[8]) {
    std::fill(std::begin(map), std::end(map), (uint16_t)0);
}
} // namespace

// 0x89307c80: a key its tracker (+0x80) already had (0x8930ad00 gives 0) goes to the arpeggio twice, a new one once;
// a velocity of 0 is the key's release
void XtSynth::noteOn(int note, float velocity) {
    arpSync();
    const int vel = velocityOf(velocity);
    const bool recorded = arpRecording.on();
    if (vel == 0 && (arp.on || recorded)) {
        noteOff(note, velocity);
        return;
    }
    if (recorded) arpRecording.noteOn(note, vel);
    if (recorded || !arp.on) {
        tgNoteOn(note, velocity);
        return;
    }
    const bool known = xtArpBit(arpKeys, note);
    xtArpSetBit(arpKeys, note);
    if (known) arp.noteOn(note, vel);
    arp.noteOn(note, vel);
    arpApply(arp);
}

// A key down at the part when the Switch went on has its note-off there (the choice here, not read in the firmware); a key
// of the arpeggio's goes to it if its tracker had it (0x8930ad40 gives 1), at velocity 64
void XtSynth::noteOff(int note, float velocity) {
    arpSync();
    if (arpRecording.on()) arpRecording.noteOff(note);
    if (xtArpBit(tgKeysAtSwitch, note) || !arp.on || arpRecording.on()) {
        xtArpClearBit(tgKeysAtSwitch, note);
        tgNoteOff(note, velocity);
        return;
    }
    if (!xtArpBit(arpKeys, note)) return;
    xtArpClearBit(arpKeys, note);
    arp.noteOff(note);
    arpApply(arp);
}

// The Hold pedal holds the arpeggio's keys while it's on (0x8930a360 into 0x89303a80; the manual's "hold pedal", the router's
// condition on it, this[0x179], not read); every other controller is the part's, as played
void XtSynth::controller(int number, int value) {
    arpSync();
    if (arpRecording.on()) arpRecording.controller(number, value);
    if (!arp.on || number != kHoldPedal || arpRecording.on()) {
        tgController(number, value);
        return;
    }
    arp.pedal(std::clamp(value, 0, 127));
    arpApply(arp);
}

// The panic: the arpeggio as built, given the patch's settings again at the next block
void XtSynth::allNotesOff() {
    arpRecording.panic();
    arp.reset();
    arpGiven = {};
    patternGiven = {};
    clearKeys(arpKeys);
    clearKeys(tgKeysAtSwitch);
    tgAllNotesOff();
}

// An F8 from outside: the ticks go on to the next 20 (0x894712f0), then the count of six (clockCount)
void XtSynth::clockIn() {
    arpTicks.f8();
    clockCount();
}

// The patch's settings and pattern as 0x8930c190 and 0x8930ca30 give them, when they have changed.  A Switch going off stops
// it (setSettings) and its tracker lets go; going on, the part's held keys keep their own note-offs.
void XtSynth::arpSync() {
    if (arpRecording.take(ctl.arpPattern, ctl.arp)) {
        arp.stop();
        arpApply(arp);
        clearKeys(arpKeys);
        arpApply(arpRecording.player());   // at its end its notes', ahead of the keys left at the part
        std::copy(std::begin(keys[0].held), std::end(keys[0].held), tgKeysAtSwitch);
    }
    const Controls& first = ctl;   // a kit's first patch's (v731), the panel's on any of its patches (v733: xtSharedOn)
    if (!(first.arpPattern == patternGiven)) {
        arp.setPattern(first.arpPattern);
        patternGiven = first.arpPattern;
    }
    if (first.arp == arpGiven) return;
    const bool was = arp.on;
    arp.setSettings(first.arp);
    arpGiven = first.arp;
    if (arp.on && !was) std::copy(std::begin(keys[0].held), std::end(keys[0].held), tgKeysAtSwitch);
    if (!arp.on) clearKeys(arpKeys);
    arpApply(arp);
}

// Each block: the ms it holds, each the clock object's ticks (0x894710e0) given to the tempo timer (0x894710b0), then the
// ms timer moves on.  After the clock's own ms and clocks in the block, before the tone update.
void XtSynth::arpBlock() {
    arpSync();
    for (int n = msDue(); n > 0; --n) arpMs();
    clockMsAcc = (clockMsAcc + kBlockMsByRate) % kRate;
}

// The same ticks step the Multi Step Modulator (XtSynthMsm.cpp, v193), whose clocks the tone task takes ahead of the
// arpeggio's notes; the arpeggio's step runs first, on its own task, leaving the Modulator's flag set
void XtSynth::arpMs() {
    if (clockExt) arpTicks.msExternal(clockSix, clockSince);
    else arpTicks.msInternal(clockPeriod());
    const int32_t d = arpTicks.take();
    if (d != 0) arp.tick(d);
    if (d != 0) sampler.tick(d);   // v723: the sampler's metronome
    if (arpRecording.on()) arpRecording.tick(d);   // v741: every ms, whose count dates a key from its step
    XtArpeggio& played = arpRecording.on() ? arpRecording.player() : arp;
    arpFlag(played);
    msmMs(d);
    arpApply(played);
}

// The Multi Step Modulator's arpeggio flag, as the arpeggio's last call left it
void XtSynth::arpFlag(XtArpeggio& from) {
    if (from.msmFlag < 0) return;
    msm.arpeggio(from.msmFlag != 0);
    from.msmFlag = -1;
}

// What it sent, to the part as the tone generator's input takes it (0x894d42e0): notes and controllers
void XtSynth::arpApply(XtArpeggio& from) {
    arpFlag(from);
    for (int i = 0; i < from.eventCount(); ++i) {
        const XtArpEvent& e = from.events()[i];
        switch (e.status & kKind) {
            case kNoteOn:
                tgNoteOn(e.d1, (float)e.d2 / kVelocityFull);
                break;
            case kNoteOff:
                tgNoteOff(e.d1, (float)e.d2 / kVelocityFull);
                break;
            case kControl:
                tgController(e.d1, e.d2);
                break;
            default:
                break;
        }
    }
    from.clearEvents();
}
