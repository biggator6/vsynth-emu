#pragma once
// The host's transport as an outside clock, 24 to the quarter (v125, XtSynth's; v712 its own, so the VC-2's part takes
// the same one: Vc2PartPlayer).  The processor reads the play head once a host block and tells the engine that plays;
// each clock falls on the block of 32 frames at 44.1 kHz it lands in.  A transport that isn't moving runs on at its
// tempo; a move of more than a clock is a locate or a loop's end, and what it passed gives none.  In the sound it stands
// in for MIDI clock's F8s.  HARDWARE_FIRMWARE.md, "The host's tempo, by the firmware's external clock".
#include <cmath>
#include <cstdint>

struct XtHostClock {
    double bpm = 0.0;    // the last it told; 0 before any
    double at = 0.0;     // the first frame of the next block, in clocks
    int64_t done = 0;    // the last whole clock given

    // Clocks in a block, at the host's tempo
    double step() const { return bpm * (32.0 * 24.0) / (60.0 * 44100.0); }
    // Clocks the next block starts with
    int due() const {
        const double d = std::floor(at + step()) - (double)done;
        return d > 0.0 ? (int)d : 0;
    }
    // Followed from where it stands: the next clock given the first not before it
    void start() { done = (int64_t)std::ceil(at) - 1; }
    void tempo(double told) {
        if (told > 0.0) bpm = told;
    }
    // Running, this host block's first frame at `ppq` quarter notes, with `ahead` frames made and not yet read
    void moved(double ppq, double ahead) {
        // Where the next block will sound: the frames between the read position and it, from there
        const double now = (ppq + ahead / 44100.0 * bpm / 60.0) * 24.0;
        const bool jumped = std::fabs(now - at) > 1.0;   // a locate or a loop's end: what it passed gives no clocks
        at = now;
        if (jumped) start();
    }
    void passed() { at += step(); }   // a block made
};
