// xt_cosm's check (XT_COSM_MAIN; out of XtCosm.cpp in v675, where it was one main): the firmware's COSM routines
// run in the SH-4 interpreter beside XtCosm's ports.  What its parts share is here, under the names main's lines
// used: the interpreter and its memory, the random sequence that runs on from one part to the next, how many values
// differed, and each type's random settings, its block written as its converter leaves it, and its compare with the
// firmware's object, which the type's own notes and its stereo notes both use (lambdas in main).  The parts, in the
// order main ran them: XtCosmCheck.cpp (main, the TVF), XtCosmDualTbCheck.cpp, XtCosmCombResCheck.cpp (the Comb
// Filter; the Resonator after the Side Band Filters), XtCosmSbfCheck.cpp, XtCosmFsLofiCheck.cpp,
// XtCosmDynamicsCheck.cpp (the Compressor, the Limiter), XtCosmDriveCheck.cpp (Wave Shape, OD/Dist),
// XtCosmAmpCheck.cpp (the Amp and Speaker Simulators), XtCosmStereoCheck.cpp.
#pragma once
#include "Sh4Interp.h"
#include "XtCheckCalls.h"
#include "XtCheckRig.h"
#include "XtCosm.h"
#include "XtSwitches.h"
#include <cstdint>

// The interpreter's memory as the check lays it out
namespace xtcosmrig {
inline constexpr uint32_t ram = 0x8C000000, sp = ram + 0xF0000;
inline constexpr uint32_t IN = ram + 0x1000, OUT = ram + 0x1100;   // a converter's patch block and its output
// the object: D = obj + 0x58; the envelopes and LFOs it reads; a block for it, and the frames
inline constexpr uint32_t OBJ = ram + 0x2000, D = OBJ + 0x58, EQ = ram + 0x3000, EC = ram + 0x3100, LQ = ram + 0x3200;
inline constexpr uint32_t LC = ram + 0x3300, BLK = ram + 0x3400, BUF = ram + 0x4000;
// the four delay buffers the pool's slot finder hands out, once the Comb Filter's notes hook it
inline constexpr uint32_t CB[4] = { ram + 0x20000, ram + 0x24000, ram + 0x28000, ram + 0x2c000 };
} // namespace xtcosmrig

struct XtCosmCheck {
    Sh4 c;
    uint32_t seed = 12345;
    long different = 0;       // over every part
    int nCases = 3000;        // notes a type; a third as many of each stereo routine
    int nStereo = 1000;
    int trace = xtSwitchInt("XT_COSM_TRACE", -1);   // the TVF's note whose blocks are printed
    XtCheckFloatAt f32{ c };
    XtCheckFloatTo wf{ c };
    XtCheckSameBits same;
    XtCheckRandom rnd{ seed };
    XtCheckRandomFloat frnd{ rnd };

    // The command line's cases: false if the text is not a number
    bool cases(const char* text) {
        if (!xtCheckInt(text, nCases)) return false;
        nStereo = nCases / 3;
        return true;
    }
    // A part's differences taken into the total: 0, a part's return when it ran
    int counted(long n) {
        different += n;
        return 0;
    }
    // The parts: each prints its lines and counts what differed; 0, or 1 when a firmware routine could not run
    int tvfConverter();    // XtCosmCheck.cpp
    int dtvfConverter();
    int tvfNotes();        // the TVF's notes, then the Dynamic TVF's
    int dualConverter();   // XtCosmDualTbCheck.cpp
    int dualNotes();
    int tbConverter();
    int tbNotes();
    int combConverter();   // XtCosmCombResCheck.cpp
    int combNotes();
    int sbfTables();       // XtCosmSbfCheck.cpp: the keyfollow tables by the firmware's powf, for the ports
    int sbfConverter();
    int sbfNotes();
    int fwExpf();          // XtCosmCombResCheck.cpp: the firmware's expf, then the Resonator
    int resConverter();
    int resNotes();
    int fsConverter();     // XtCosmFsLofiCheck.cpp
    int fsNotes();
    int lofiConverter();
    int lofiNotes();
    int compConverter();   // XtCosmDynamicsCheck.cpp
    int compNotes();
    int limConverter();
    int limNotes();
    int wsConverter();     // XtCosmDriveCheck.cpp
    int wsNotes();
    int odConverter();
    int odNotes();
    int ampConverter();    // XtCosmAmpCheck.cpp
    int ampNotes();
    int spkConverter();
    int spkNotes();
    int stereo();          // XtCosmStereoCheck.cpp: every type's stereo routine

    // A type's random settings; its block written at BLK as its converter leaves it (cosm: which COSM's Matrix
    // numbers); whether the firmware's object holds what the port does
    XtDualParams dualParams();
    void writeDual(const XtDualBlock& b);
    XtTbParams tbParams();
    void writeTb(const XtTbBlock& b);
    bool tbSame(const XtCosmTb& port, bool states);
    XtCombParams combParams();
    void writeComb(const XtCombBlock& b);
    bool combSame(const XtCosmComb& port);
    float pitchOf();       // a note's pitch ratio: 1, near 1, far below or far above
    XtSbfParams sbfParams(bool second);
    void writeSbf(const XtSbfBlock& b, int cosm);
    bool sbfSame(const XtCosmSbf& port, bool second);
    XtResParams resParams();
    void writeRes(const XtResBlock& b, int cosm);
    bool resSame(const XtCosmRes& port);
    XtFsParams fsParams();
    void writeFs(const XtFsBlock& b, int cosm);
    bool fsSame(const XtCosmFs& port);
    XtLofiParams lofiParams();
    void writeLofi(const XtLofiBlock& b, int cosm);
    bool lofiSame(const XtCosmLofi& port);
    XtCompParams compParams();
    void writeComp(const XtCompBlock& b);
    bool compSame(const XtCosmComp& port);
    XtLimParams limParams();
    void writeLim(const XtLimBlock& b);
    bool limSame(const XtCosmLim& port);
    XtWsParams wsParams();
    void writeWs(const XtWsBlock& b, int cosm);
    bool wsSame(const XtCosmWs& port);
    XtOdParams odParams();
    void writeOd(const XtOdBlock& b, int cosm);
    bool odSame(const XtCosmOd& port);
    XtAmpParams ampParams();
    void writeAmp(const XtAmpBlock& b, int cosm);
    bool ampSame(const XtCosmAmp& port);
    bool spkSame(const XtCosmSpk& port);
    // The stereo routines' compares: both channels' states at the object, and a delay buffer
    bool stateSame(const float* st, int n);
    bool bufSame(uint32_t k, const float* p, int n);
};

// The parts in the order main runs them, which the random sequence and the hooks depend on
inline constexpr int (XtCosmCheck::* const kXtCosmParts[])() = {
    &XtCosmCheck::tvfConverter,  &XtCosmCheck::dtvfConverter, &XtCosmCheck::tvfNotes,
    &XtCosmCheck::dualConverter, &XtCosmCheck::dualNotes,     &XtCosmCheck::tbConverter,
    &XtCosmCheck::tbNotes,       &XtCosmCheck::combConverter, &XtCosmCheck::combNotes,
    &XtCosmCheck::sbfTables,     &XtCosmCheck::sbfConverter,  &XtCosmCheck::sbfNotes,
    &XtCosmCheck::fwExpf,        &XtCosmCheck::resConverter,  &XtCosmCheck::resNotes,
    &XtCosmCheck::fsConverter,   &XtCosmCheck::fsNotes,       &XtCosmCheck::lofiConverter,
    &XtCosmCheck::lofiNotes,     &XtCosmCheck::compConverter, &XtCosmCheck::compNotes,
    &XtCosmCheck::limConverter,  &XtCosmCheck::limNotes,      &XtCosmCheck::wsConverter,
    &XtCosmCheck::wsNotes,       &XtCosmCheck::odConverter,   &XtCosmCheck::odNotes,
    &XtCosmCheck::ampConverter,  &XtCosmCheck::ampNotes,      &XtCosmCheck::spkConverter,
    &XtCosmCheck::spkNotes,      &XtCosmCheck::stereo,
};
