// What xt_analog's check runs on (XtAnalogCheck.h; XT_ANALOG_MAIN, out of XtAnalog.cpp in v676, where it was one
// main): main's own variables, under the names its lines use, as the members of one object, in the order main
// declared them, so each address still follows from the ones before it.  The interpreter and its memory, the
// counts of what differed, the ports the firmware's objects are compared with, and the types the passes share.
#pragma once
#include "Sh4Interp.h"
#include "XtAnalog.h"
#include "XtCheckRig.h"
#include "XtCosm.h"
#include "XtFirmware.h"
#include <bit>
#include <cstdint>
#include <memory>
#include <vector>

struct XtAnalogCheckRig {
    char** argv = nullptr;           // main's, for the passes that load more of the image's tables
    static constexpr float kHalf = 0.5f;
    static constexpr float K(uint32_t u) { return std::bit_cast<float>(u); }   // a constant as rom.2 stores it
    Sh4 c;
    static constexpr uint32_t ram = 0x8C000000, sp = ram + 0xF0000, P = ram, OUT = ram + 0x400, part = ram + 0x800,
        zero = ram + 0xC00;
    static constexpr uint32_t V = ram + 0x10000, EP = ram + 0x18000, EF = ram + 0x18100, EW = ram + 0x18200,
        EA = ram + 0x18300, LF = ram + 0x18400, BUF = ram + 0x19000;
    uint32_t seed = 12345u;          // XT_ANALOG_SEED: another seed
    XtCheckFloatAt f32{ c };         // XtCheckRig.h
    XtCheckFloatTo wf{ c };
    XtCheckSameBits same;
    XtCheckRandom rnd{ seed };
    XtCheckRandomFloat frnd{ rnd };
    int nPcm = 3000;                 // the command line's cases: the PCM pass's notes
    bool pcmOnly = false;            // XT_ANALOG_ONLY=pcm: the PCM pass alone
    int nCases = 3000;               // the other passes' notes: nPcm, or 0 when pcmOnly
    std::vector<uint8_t> z = std::vector<uint8_t>(0x1000, 0);
    int mtx = 0;
    struct Case {
        XtAnalogParams p;
        int key, key2, vel, coarse, kf, fine, gainDb, level, levelKf, fatCurve, fatSens, pwCurve, pwSens;
    };
    // the converter's input, as the OSC table updater (0x894e55d0) lays it out
    int oscIdx = 0;                             // the input's +2: 0 OSC 1, 1 OSC 2
    // The converter
    long cb = 0, cn = 0;
    static constexpr int kSub = 13, kWaves = 24;   // from kSub the same waveforms with the sub oscillator on
    static constexpr int waves[kWaves] = { 0, 1, 2, 3, 4, 5, 8, 6, 7, 10, 9, 11, 12, 0, 1, 2, 3, 4, 5, 8, 6, 7, 10,
        9 };
    static constexpr const char* waveName[kWaves] = { "saw", "square", "triangle", "sine", "ramp", "juno", "noise",
        "hq-saw", "hq-square", "la-square", "la-saw", "super-saw", "feedback-osc", "sub saw", "sub square",
        "sub triangle", "sub sine", "sub ramp", "sub juno", "sub noise", "sub hq-saw", "sub hq-square",
        "sub la-square", "sub la-saw" };
    static constexpr uint32_t routine[13] = { 0x895063f0, 0x895060e0, 0x89508c20, 0x89508aa0, 0x895094c0,
        0x89508800, 0x89509030, 0x89508db0, 0x89504a40, 0x89508540, 0x895081f0, 0x89507520, 0x89507900 };
    static constexpr uint32_t subRoutine[11] = { 0x895063f0, 0x895060e0, 0x89508f30, 0x89509360, 0x89509680,
        0x89508960, 0x89509230, 0x89508060, 0x89504a40, 0x89508670, 0x89508350 };
    XtAnalogOsc osc;
    XtAnalogShared shared;
    static constexpr uint32_t kSsCount = 0x8987c894;
    static constexpr uint32_t kFbFlags = 0x89ff0c4c, kFbLines = 0x89fe4e74;
    long nb = 0, nn = 0, wb = 0, db[kWaves] = {}, dn[kWaves] = {}, mb = 0;
    float peak[kWaves] = {};
    int code = 2;
    bool allFields = false;                    // the sub passes
    // the voice's words after the converter's block that no port field holds: unchanged by the sub oscillator's code
    long ob = 0;
    std::vector<uint32_t> otherWords;
    std::vector<uint32_t> otherAtStart;
    long bad = 0;                    // what differed, over the passes
    // the passes' notes, of nCases (XtAnalogCheck::cases)
    int nHq = 0, nLa = 0, nCal = 0, nSs = 0, nSub = 0, nSubAll = 0, nSubCal = 0, nMix = 0, nTone = 0;
    const uint32_t TN = ram + 0x40000, V1 = TN + 0x20, V2 = TN + 0x9d4, MODO = TN + 0x1708, BL1 = ram + 0x3f000, BL2 = ram + 0x3f100,
                   MI = ram + 0x3f200, MB = ram + 0x3f300, STUB = ram + 0x3f400;
    static constexpr uint32_t kBuf1 = 0x89d2c810, kBuf2 = 0x89d2c910, kBufMix = 0x89d2ca10;
    uint32_t mask1 = 0, mask2 = 0;
    XtAnalogOsc to[2];
    const uint32_t tv[2] = { V1, V2 }, tb[2] = { BL1, BL2 };
    struct Field { uint32_t off; float v; };
    long tb_ = 0, tn_ = 0, tm_ = 0, tl_ = 0;
    long waveBlocks[14] = {};
    bool modForceC = true;                       // not under FM: its c runs away, see the FM pass
    int modType = -1;                            // the tone passes with the MOD on: its Type
    long modL2Blocks = 0, modLaSaw = 0, modSyncBlocks = 0;
    float modL2Max = 0;
    XtMod toneMod;
    XtModBlock toneB;
    XtModShared* modPool = new XtModShared;      // and FM's lines, in step with the firmware's (0 at startup)
    static constexpr uint32_t kFmL = 0x89f91c5c, kFmR = 0x89f9d65c;
    bool xmodPass = false;
    const uint32_t TB = ram + 0x3a000;
    long oo = 0, on_ = 0;
    const uint32_t MODB = ram + 0x3e000;
    long xb = 0, xn = 0, xd = 0, xm = 0;
    float xPeak = 0;
    const uint32_t MOBJ = ram + 0x3d000, MOB2 = ram + 0x3d100, ML1 = ram + 0x3d200, ML2 = ram + 0x3d300, MOUT = ram + 0x3d400;
    long mcn = 0, mcb = 0;
    // the object alone
    long modN = 0, modD = 0, modB = 0, modPlain = 0;
    float modPeak = 0;
    XtMod mObj;
    XtModBlock mB1, mB2;
    const uint32_t kOs = ram + 0x3a900, SIN = ram + 0x3f500, kCosm[2] = { TN + 0x1388, TN + 0x14ec }, kCosmB[2] = { TB + 0x5ec, TB + 0x634 };
    const uint32_t kCosmBuf = ram + 0x50000;
    float sEnv[14], sRate[14], sStart[14], sLfo[8];
    bool sAtk[2] = {};
    uint32_t sBufNext = 0;
    uint32_t sm1 = 0, sm2 = 0;                   // the masks, as the renders hold them
    struct SBlocks {
        XtTvfBlock tvf; XtDualBlock dual; XtTbBlock tb; XtCombBlock comb; XtSbfBlock sbf; XtResBlock res; XtFsBlock fs; XtLofiBlock lofi;
        XtCompBlock comp; XtLimBlock lim; XtWsBlock ws; XtOdBlock od; XtAmpBlock amp; XtSpkBlock spk;
    };
    std::unique_ptr<XtCosmSection[]> sect = std::make_unique<XtCosmSection[]>(2);
    long sN = 0, sB = 0, sD[3] = {}, sNotes[3] = {}, sTypes[16] = {}, sOn2[3] = {}, sSync[3] = {}, sXmod = 0, sOff = 0, sPitch = 0;
    float sPeak = 0;
    static constexpr uint32_t kRender[3] = { 0x894f6d40, 0x894f6e20, 0x894f6f40 };
    static constexpr int kSTone = 12;
    long fN = 0, fB = 0;
    uint32_t fFlag[2] = {};
    static constexpr uint32_t kWaves2 = 0x8D000000;
    struct PcmWave {
        int type = 1, ch = 1;
        long frames = 0;
        std::vector<int16_t> pcm;
        std::vector<uint8_t> vpdt;
        std::vector<XtRecord> recs;
        XtMbBands bands;
        XtMbWave w;
        XtSoloPlan plan;
        uint32_t vp = 0, samp = 0, band[5] = {}, hdr = 0, tune = 0, cache = 0;
    };
    static constexpr int kPw = 6, kPwFrames = 6000;
    static constexpr int kPwTempo = 1200000;   // the header's +0x1c, what the block's +0x60 is set to meet
    PcmWave pw[kPw];
    XtFwBandReads bandReads;
    struct PcmKnobs { int key, key2, vel, coarse, kf, fine, gainDb, level, levelKf, levelLfo, velCurve, velSens, pitch, pEnv, pLfo, time, offset, timeKf, tEnv, tLfo, formant, formantKf, fEnv, fLfo, energy, orig; };
    struct PcmVoice {
        const PcmWave* W = nullptr;
        XtMbPlayer mb;
        XtSoloVoice solo;
        PcmKnobs k{};
        XtLoop loop;
        bool robot = false;
        float curA = 1, curF = 1, curWalk = 1, curG = 0, curGain = 0;
    };
    PcmVoice pv[2];
    // pcmCase's own values, one note's (v680): its steps take them by a structured binding
    struct PcmCase {
        int g = 0, osc1 = 0;
        const PcmWave* wave[2] = {};
        Case k1{};
        bool analog1 = false, modOn = false;
        float eOut[9] = {}, lOut[3] = {};
        bool atk[2] = {};
        XtAnalogBlock pb1{};
    };
    PcmCase pc;
    struct PcmTargets { float ratio = 1, formant = 1, walk = 1, energy = 0, gain = 0; };   // a PCM OSC's, from its knobs
    long pn = 0, pd = 0, pb = 0, pm = 0, pm2 = 0, pbl = 0, pOut2 = 0;
    double pMax = 0;
    long pByType[6] = {};
    uint32_t flagCosm[2] = {}, flagTva = 0;
    int nCosm = 0;
    long fn = 0, fb = 0;
};
