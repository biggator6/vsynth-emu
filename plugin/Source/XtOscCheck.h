// xt_osc's check (XT_OSC_MAIN; out of XtOsc.cpp in v673, where it was one main): the firmware's OSC routines run
// in the SH-4 interpreter beside XtOsc's ports.  What its parts share is here, under the names main's lines used:
// the interpreter and its memory, the Matrix's value and the clock the hooks return, the random sequence that runs
// on from one part to the next, and how many values differed.  Its parts, in the order main ran them:
// XtOscCheck.cpp (the converters), XtOscPitchCheck.cpp (pitch, then a note's tuning), XtOscPortaCheck.cpp (the
// portamento, then the keys).
#pragma once
#include "Sh4Interp.h"
#include "XtCheckCalls.h"
#include "XtCheckRig.h"
#include "XtOsc.h"
#include <cstdint>

// The interpreter's memory as the check lays it out
namespace xtoscrig {
inline constexpr uint32_t ram = 0x8C000000, sp = ram + 0xF0000;
inline constexpr uint32_t P = ram, out = ram + 0x400, part = ram + 0x800;   // the converter's patch, output and part
inline constexpr uint32_t zero = ram + 0xC00;                               // the block the controller getters return
inline constexpr uint32_t V = ram + 0x10000, ENV = ram + 0x18000, LFO = ram + 0x18200;   // a voice, its envelope, LFO
inline constexpr uint32_t RO = ram + 0x20200, RS = ram + 0x20300;           // a pitch ramp and its settings
} // namespace xtoscrig

struct XtOscCheck {
    Sh4 c;
    int mtx = 0;             // what the matrix fetch (0x894d96d0) returns: the case's modulation
    int32_t nowMs = 0;       // what the system clock (0x89301940) returns, once keys() hooks it
    uint32_t seed = 12345;
    long different = 0;      // over every part
    XtCheckFloatAt f32{ c };   // XtCheckRig.h, where these stand from v675
    XtCheckFloatTo wf{ c };
    XtCheckSameBits bitsEq;
    XtCheckRandom rnd{ seed };

    // The memory mapped, and the matrix fetch and the controller getters hooked, once the ROM is loaded
    void hooks();
    // A part's differences taken into the total: 0, a part's return when it ran
    int counted(long n) {
        different += n;
        return 0;
    }
    // The parts: each prints its lines and counts what differed; 0, or 1 when a firmware routine could not run
    int fwPowf();          // XtOscCheck.cpp: powf at 2
    int variPhrase();      // the VariPhrase converter's Time and Formant slots
    int fwExp2();
    int velocity();
    int levels();          // the converter's level slots
    int gainTarget();
    int pitch10();         // XtOscPitchCheck.cpp
    int pitchSlots();      // the converter's pitch slots
    int pitchTarget();     // and the voice update's step
    int portaSettings();   // XtOscPortaCheck.cpp
    int pitchRamp();
    int tuning();          // XtOscPitchCheck.cpp: a note's tuning
    int bend();
    int keyState();        // XtOscPortaCheck.cpp
    int legatoRamp();
    int keyFollowKey();
    // What the ramps' parts share (XtOscPortaCheck.cpp): a pitch ramp made by the firmware's constructor, false if
    // it could not run; and the legato ramp's random settings, written for the firmware, and its random cents
    bool newRamp();
    XtPortaSettings settings();
    float cents();
};

// The parts in the order main runs them, which the random sequence and the hooks depend on
inline constexpr int (XtOscCheck::* const kXtOscParts[])() = {
    &XtOscCheck::fwPowf,        &XtOscCheck::variPhrase, &XtOscCheck::fwExp2,      &XtOscCheck::velocity,
    &XtOscCheck::levels,        &XtOscCheck::gainTarget, &XtOscCheck::pitch10,     &XtOscCheck::pitchSlots,
    &XtOscCheck::pitchTarget,   &XtOscCheck::portaSettings, &XtOscCheck::pitchRamp, &XtOscCheck::tuning,
    &XtOscCheck::bend,          &XtOscCheck::keyState,   &XtOscCheck::legatoRamp,  &XtOscCheck::keyFollowKey,
};
