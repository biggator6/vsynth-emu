// xt_analog's check (XT_ANALOG_MAIN; out of XtAnalog.cpp in v676, where it was one main): the firmware's analog
// oscillator, the MOD section, the tone's render on each Structure Type and its PCM voices, run in the SH-4
// interpreter beside XtAnalog's ports.  What the passes run on is XtAnalogCheckRig.h, main's variables as members.
// Here: the passes, in the order main ran them, and what they share, which main had as lambdas.  Their files:
// XtAnalogCheck.cpp (main, the converter), XtAnalogVoiceCheck.cpp and XtAnalogVoiceCaseCheck.cpp (one voice),
// XtAnalogToneCheck.cpp and XtAnalogToneCaseCheck.cpp (both voices in a tone), XtAnalogOrderCheck.cpp (the
// note-ons' order, X-MOD), XtAnalogModCheck.cpp, XtAnalogStructCheck.cpp and XtAnalogStructCaseCheck.cpp (the
// Structure Types), XtAnalogPcmCheck.cpp and XtAnalogPcmCaseCheck.cpp (PCM on OSC 2), XtAnalogFlagCheck.cpp.
#pragma once
#include "XtAnalogCheckRig.h"
#include "XtAnalogSys.h"
#include "XtCheckCalls.h"
#include "XtFloat.h"
#include "XtSwitches.h"

struct XtAnalogCheck : XtAnalogCheckRig {
    // The command line's cases (nullptr: 3000) and the switches: false if the text is not a number
    bool cases(const char* text);
    // The passes: each prints its lines and adds what differed to bad; 0, or 1 when a firmware routine could not run
    int open();            // XtAnalogCheck.cpp: the image, the calibration, the hooks every pass runs on
    int converter();
    int voiceRig();        // XtAnalogVoiceCheck.cpp
    int voices();          // the waveforms, then HQ and LA
    int laTonesPlain();    // LA on the system's other Tones and Tone KFs
    int superSaw();
    int feedback();
    int subVoices();       // the sub oscillator on
    int laTonesSub();
    int mixed();
    int osc2Converter();   // XtAnalogToneCheck.cpp
    int toneRig();
    int tones();
    int order();           // XtAnalogOrderCheck.cpp: the order of the tone's note-ons
    int xmodConverter();
    int xmod();
    int mod();             // XtAnalogModCheck.cpp
    int structRig();       // XtAnalogStructCheck.cpp
    int structures();      // XtAnalogStructCaseCheck.cpp
    int pcmRig();          // XtAnalogPcmCheck.cpp
    int pcm();             // XtAnalogPcmCaseCheck.cpp
    int stereoFlag();      // XtAnalogFlagCheck.cpp

    // What the passes share (lambdas in main), in main's order
    bool systemUpdate();   // the system's update after its parameters change (0x894e5f80)
    int laTones(const char* pass, int n, int g0, int w0);
    float velFactor(int vel, int curve, int sens);
    bool converterCases(int n, int wave);
    uint32_t envAt(uint32_t e);
    uint32_t lfoAt(uint32_t l);
    int d63();             // a parameter's draws, by the types' ranges
    int d127();
    int d20();
    int d100();
    static float absMax(const float* a);
    Case newCase(bool wide);
    void writeInput(const Case& k);
    XtAnalogBlock portBlock(const Case& k);
    bool linesSame();
    bool stateSame(bool full);
    void dump(const char* what, int g, int blk);
    bool otherSame();
    bool voiceCase(int g, int wi);
    void report(const char* pass, int cases, int w0, int w1);
    std::vector<Field> floats(const XtAnalogOsc& o);
    bool fieldsSame(int n);
    bool toneLines();
    void modInput(const XtModParams& p);
    XtModParams modParams(int type);
    bool modBlockSame(uint32_t B, const XtModBlock& b);
    bool modConvert(const XtModParams& p, uint32_t B, XtModBlock& b);
    bool modSame(uint32_t O, const XtMod& m);
    bool modLinesSame(int tone);
    void drawAttacks(bool (&atk)[2]);   // each OSC's amp envelope's attack, 0 or 25, as a note's draws it (v680)
    bool toneCase(int g);
    bool orderCase(int g);
    bool xmCase(int g);
    bool modConverter(int n, int types);
    void modFill(float* a, int kind);
    bool modObjCase(int g, const std::vector<int>& types);
    bool modObjPass(const char* name, const std::vector<int>& types);
    bool modTonePass(const char* name, int type);
    bool cosmConvert(int k, int type, int key, SBlocks& b);
    void cosmNoteOn(XtCosmSection& s, const SBlocks& b, float pitch, float root, int k);
    bool structCase(int g, int structure, int blocks);
    PcmKnobs newPcm();
    void pcmInput(const PcmKnobs& k, const PcmWave& W, int osc, bool loop = false, bool robot = false);
    void pcmLoop(const PcmWave& W, const XtLoop& l);
    bool pcmCase(int g);
    // pcmCase's steps, in its order (v680), on the values of pc
    void pcmDraw();
    PcmTargets pcmTargets(int n, bool start);
    bool pcmValuesSame(int n, const char* where, int blk);
    bool pcmBind();
    bool pcmNoteOns();
    bool pcmModOn();
    bool pcmBlocks();                // XtAnalogPcmBlockCheck.cpp, with the two below
    bool pcmUpdate(int blk);
    int pcmBlock(int blk);           // 0 on, 1 the note stopped at a read outside memory, -1 an error
    bool pcmStop();
};

// The passes in the order main runs them, which the random sequence, the hooks and the voices' states depend on
inline constexpr int (XtAnalogCheck::* const kXtAnalogParts[])() = {
    &XtAnalogCheck::open,          &XtAnalogCheck::converter,     &XtAnalogCheck::voiceRig,
    &XtAnalogCheck::voices,        &XtAnalogCheck::laTonesPlain,  &XtAnalogCheck::superSaw,
    &XtAnalogCheck::feedback,      &XtAnalogCheck::subVoices,     &XtAnalogCheck::laTonesSub,
    &XtAnalogCheck::mixed,         &XtAnalogCheck::osc2Converter, &XtAnalogCheck::toneRig,
    &XtAnalogCheck::tones,         &XtAnalogCheck::order,         &XtAnalogCheck::xmodConverter,
    &XtAnalogCheck::xmod,          &XtAnalogCheck::mod,           &XtAnalogCheck::structRig,
    &XtAnalogCheck::structures,    &XtAnalogCheck::pcmRig,        &XtAnalogCheck::pcm,
    &XtAnalogCheck::stereoFlag,
};
