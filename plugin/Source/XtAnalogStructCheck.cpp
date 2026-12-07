// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): the Structure Types: the rig, a COSM section's block and note-on.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

// a parameter's draws, by the types' ranges
int XtAnalogCheck::d63() {
    return (int)(rnd() % 127) - 63;
}
int XtAnalogCheck::d127() {
    return (int)(rnd() % 128);
}
int XtAnalogCheck::d20() {
    return (int)(rnd() % 41) - 20;
}
int XtAnalogCheck::d100() {
    return (int)(rnd() % 201) - 100;
}

float XtAnalogCheck::absMax(const float* a) {
    float p = 0;
    for (int i = 0; i < 64; ++i) p = std::fmax(p, std::fabs(a[i]));
    return p;
}

// COSM section k's block: the firmware's own converter into the tone block, the port's beside it
bool XtAnalogCheck::cosmConvert(int k, int type, int key, SBlocks& b) {
    const float va = frnd(0, 1), vb = frnd(0, 1);
    std::vector<uint8_t> z2(0x80, 0);
    c.write(SIN, z2.data(), 0x80);
    c.wr8(SIN + 2, (uint8_t)k); c.wr8(SIN + 3, (uint8_t)key);
    wf(SIN + 0x34, va); wf(SIN + 0x38, vb);
    std::vector<int> v;
    uint32_t conv = 0;
    switch (type) {
    case 0: case 1: {
        XtTvfParams p;
        p.filter = (int)(rnd() % 12); p.q = d127(); p.qLfo = d63(); p.qEnv = d63(); p.cutoff = d127(); p.keyfollow = d20(); p.cutoffLfo = d63(); p.cutoffEnv = d63();
        if (type == 0) { v = { p.filter, p.q, p.qLfo, p.qEnv, p.cutoff, p.keyfollow, p.cutoffLfo, p.cutoffEnv }; conv = 0x894dd870; b.tvf = xtTvfBlock(p, key, va, vb); }
        else {
            p.qOwn = d63(); p.cutoffOwn = d63();
            v = { p.filter, p.q, p.qLfo, p.qOwn, p.qEnv, p.cutoff, p.keyfollow, p.cutoffLfo, p.cutoffOwn, p.cutoffEnv };
            conv = 0x894dda40; b.tvf = xtDtvfBlock(p, key, va, vb);
        }
        break;
    }
    case 2: {
        XtDualParams p;
        p.type = (int)(rnd() % 3); p.freq1 = d127(); p.kf1 = d20(); p.q1 = d127(); p.lfo1 = d63(); p.env1 = d63(); p.freq2 = d127(); p.kf2 = d20(); p.q2 = d127(); p.lfo2 = d63(); p.env2 = d63();
        v = { p.type, p.freq1, p.kf1, p.q1, p.lfo1, p.env1, p.freq2, p.kf2, p.q2, p.lfo2, p.env2 };
        conv = 0x894dd690; b.dual = xtDualBlock(p, key, va, vb);
        break;
    }
    case 3: {
        XtTbParams p;
        p.lpfCutoff = d127(); p.lpfKf = d20(); p.lpfLfo = d63(); p.lpfEnv = d63(); p.q = d127(); p.qFollow = d63(); p.hpfCutoff = d127(); p.hpfKf = d20(); p.hpfLfo = d63(); p.hpfEnv = d63(); p.gain = d127();
        v = { p.lpfCutoff, p.lpfKf, p.lpfLfo, p.lpfEnv, p.q, p.qFollow, p.hpfCutoff, p.hpfKf, p.hpfLfo, p.hpfEnv, p.gain };
        conv = 0x894de110; b.tb = xtTbBlock(p, key, va, vb);
        break;
    }
    case 4: {
        XtCombParams p;
        p.octave = (int)(rnd() % 5); p.detune = d100(); p.detuneLfo = d63(); p.detuneEnv = d63(); p.tone = d127(); p.toneLfo = d63(); p.toneEnv = d63();
        v = { p.octave, p.detune, p.detuneLfo, p.detuneEnv, p.tone, p.toneLfo, p.toneEnv };
        conv = 0x894dd4f0; b.comb = xtCombBlock(p, va, vb);
        break;
    }
    case 5: case 6: {
        XtSbfParams p;
        p.second = type == 6;
        p.hpf = d127(); p.q = d127(); p.lpf = d127(); p.lpfKf = d20(); p.subDetune = d100(); p.octave = (int)(rnd() % 3); p.detune = d100(); p.detuneLfo = d63(); p.detuneOwn = d63(); p.detuneEnv = d63();
        p.width = d127(); p.widthKf = d20(); p.widthLfo = d63(); p.widthOwn = d63(); p.widthEnv = d63();
        if (type == 5) v = { p.hpf, p.lpf, p.lpfKf, p.subDetune, p.octave, p.detune, p.detuneLfo, p.detuneOwn, p.detuneEnv, p.width, p.widthKf, p.widthLfo, p.widthOwn, p.widthEnv };
        else v = { p.q, p.lpf, p.lpfKf, p.octave, p.detune, p.detuneLfo, p.detuneOwn, p.detuneEnv, p.width, p.widthKf, p.widthLfo, p.widthOwn, p.widthEnv };
        conv = type == 5 ? 0x894dd0a0 : 0x894dd2c0; b.sbf = xtSbfBlock(p, key, va, vb);
        break;
    }
    case 7: {
        XtResParams p;
        p.type = (int)(rnd() % 3); p.size = d127(); p.sizeKf = d20(); p.sizeLfo = d63(); p.sizeEnv = d63(); p.balance = (int)(rnd() % 101); p.balanceLfo = d63(); p.balanceEnv = d63();
        v = { p.type, p.size, p.sizeKf, p.sizeLfo, p.sizeEnv, p.balance, p.balanceLfo, p.balanceEnv };
        conv = 0x894dcf00; b.res = xtResBlock(p, key, va, vb);
        break;
    }
    case 8: {
        XtFsParams p;
        p.depth = d127(); p.depthKf = d20(); p.depthLfo = d63(); p.depthEnv = d63(); p.balance = (int)(rnd() % 101); p.balanceLfo = d63(); p.balanceEnv = d63();
        v = { p.depth, p.depthKf, p.depthLfo, p.depthEnv, p.balance, p.balanceLfo, p.balanceEnv };
        conv = 0x894ddde0; b.fs = xtFsBlock(p, key, va, vb);
        break;
    }
    case 9: {
        XtLofiParams p;
        p.bitDown = (int)(rnd() % 16); p.rateDown = (int)(rnd() % 6); p.filter = d127(); p.filterKf = d20(); p.filterLfo = d63(); p.filterEnv = d63(); p.balance = (int)(rnd() % 101); p.balanceLfo = d63(); p.balanceEnv = d63();
        v = { p.bitDown, p.rateDown, p.filter, p.filterKf, p.filterLfo, p.filterEnv, p.balance, p.balanceLfo, p.balanceEnv };
        conv = 0x894ddf80; b.lofi = xtLofiBlock(p, key, va, vb);
        break;
    }
    case 10: {
        XtCompParams p;
        p.attack = d127(); p.sustain = d127(); p.level = d127();
        v = { p.attack, p.sustain, p.level };
        conv = 0x894ddc50; b.comp = xtCompBlock(p);
        break;
    }
    case 11: {
        XtLimParams p;
        p.threshold = d127(); p.ratio = (int)(rnd() % 4); p.attack = d127(); p.release = d127(); p.level = d127();
        v = { p.threshold, p.ratio, p.attack, p.release, p.level };
        conv = 0x894ddd20; b.lim = xtLimBlock(p);
        break;
    }
    case 12: {
        XtWsParams p;
        p.type = (int)(rnd() % 6); p.level = d127(); p.drive = d127(); p.driveEnv = d63(); p.driveLfo = d63(); p.tone = d127(); p.toneKf = d20(); p.toneLfo = d63(); p.toneEnv = d63();
        v = { p.type, p.level, p.drive, p.driveEnv, p.driveLfo, p.tone, p.toneKf, p.toneLfo, p.toneEnv };
        conv = 0x894dcbf0; b.ws = xtWsBlock(p, key, va, vb);
        break;
    }
    case 13: {
        XtOdParams p;
        p.type = (int)(rnd() & 1); p.level = d127(); p.drive = d127(); p.driveLfo = d63(); p.driveEnv = d63(); p.tone = d127(); p.toneKf = d20(); p.toneLfo = d63(); p.toneEnv = d63();
        v = { p.type, p.level, p.drive, p.driveLfo, p.driveEnv, p.tone, p.toneKf, p.toneLfo, p.toneEnv };
        conv = 0x894dc8b0; b.od = xtOdBlock(p, key, va, vb);
        break;
    }
    case 14: {
        XtAmpParams p;
        p.type = (int)(rnd() % 3); p.bass = d127(); p.middle = d127(); p.treble = d127(); p.level = d127(); p.gain = d127(); p.gainLfo = d63(); p.gainEnv = d63();
        v = { p.type, p.bass, p.middle, p.treble, p.level, p.gain, p.gainLfo, p.gainEnv };
        conv = 0x894dcd80; b.amp = xtAmpBlock(p, va);
        break;
    }
    default: {
        b.spk = { (int)(rnd() % 12) };
        v = { b.spk.type };
        conv = 0x894dcef0;
        break;
    }
    }
    for (size_t i = 0; i < v.size(); ++i) c.wr16(SIN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)v[i]);
    return c.call(conv, { SIN, kCosmB[k] }, sp);
}

// the port's note-on, the envelopes' and LFO's outputs as at the firmware's (XtSynth::startVoice)
void XtAnalogCheck::cosmNoteOn(XtCosmSection& s, const SBlocks& b, float pitch, float root, int k) {
    const uint32_t ea = 9 + 2 * (uint32_t)k, eb = ea + 1;
    const float aS = sStart[ea], aO = sEnv[ea], aR = sRate[ea], bS = sStart[eb], bO = sEnv[eb], bR = sRate[eb], l = sLfo[3 + k];
    switch (s.type) {
    case 2: s.dual.noteOn(b.dual, aS, aO, aR, l, bS, bO, bR, l); break;
    case 3: s.tb.noteOn(b.tb, aO, l, bO, l); break;
    case 4: s.comb.noteOn(b.comb, pitch, root, bS, bO, bR, l, aS, aO, aR, l); break;
    case 5: case 6: s.sbf.noteOn(b.sbf, pitch, root, bS, bO, bR, l, aS, aO, aR, l); break;
    case 7: s.res.noteOn(b.res, aS, aO, aR, l, bS, bO, bR, l); break;
    case 8: s.fs.noteOn(b.fs, aS, aO, aR, l, bS, bO, bR, l); break;
    case 9: s.lofi.noteOn(b.lofi, aS, aO, aR, l, bS, bO, bR, l); break;
    case 10: s.comp.noteOn(b.comp); break;
    case 11: s.lim.noteOn(b.lim); break;
    case 12: s.ws.noteOn(b.ws, aS, aO, aR, l, bS, bO, bR, l); break;
    case 13: s.od.noteOn(b.od, aS, aO, aR, l, bS, bO, bR, l); break;
    case 14: s.amp.noteOn(b.amp, aS, aO, aR, l); break;
    case 15: s.spk.noteOn(b.spk); break;
    default: s.tvf.noteOn(b.tvf, bS, bO, bR, l, aS, aO, aR, l); break;
    }
}

int XtAnalogCheck::structRig() {
    // The Structure Types.  A tone run by the firmware's own note-on (0x894f5e60), update
    // (0x894f75f0) and render (through its pointer at +0x1774), the two OSCs, the MOD and
    // both COSM sections live, on any of the sixteen types.  Only the envelopes' and LFOs'
    // note-ons and ticks are hooked, for outputs the check sets, and the TVA stubbed.
    for (uint32_t a : { 0x894ee480u, 0x894edf70u, 0x894eef70u, 0x894f7330u }) c.unhook(a);
    c.wr32(0x898585dc, kOs);                     // the OS's lock owner
    for (uint32_t a : { 0x89301920u, 0x89301930u, 0x894f54b0u, 0x894f5560u, 0x894f5360u, 0x894efdf0u, 0x894f1050u }) c.hook(a, [](Sh4& m) { m.ret(0); });
    for (uint32_t k : kCosm) if (!c.call(0x894edec0, { k }, sp)) { std::fprintf(stderr, "cosm: %s\n", c.error().c_str()); return 1; }   // its vtable
    if (!c.call(0x894fc4c0, {}, sp)) { std::fprintf(stderr, "tb constants: %s\n", c.error().c_str()); return 1; }                       // run at start-up
    {   // the keyfollow tables, as XtSynth sets them
        std::vector<float> v;
        if (!xtFwCosmKeySquares(v)) { std::fprintf(stderr, "key squares failed\n"); return 1; }
        xtCosmSetKeySquares(v.data());
        if (!xtFwOscTimeKeyScales(v)) { std::fprintf(stderr, "key scales failed\n"); return 1; }
        xtOscSetTimeKeyScales(v.data());
    }
    c.hook(0x894f0130, [&](Sh4& m) {             // an envelope's note-on: the outputs this note starts from
        const uint32_t e = (m.r[4] - (TN + 0x1780)) / 0x70;
        if (e < 14) {
            const uint32_t E = envAt(e);
            wf(E + 0x4c, sEnv[e]); wf(E + 0x54, sRate[e]); wf(E + 0x58, sStart[e]);
            if (e == 4 || e == 8) { wf(E + 0x1c, sAtk[e / 4 - 1] ? 25.0f : 0.0f); wf(E + 0x2c, 0.0f); }
        }
        m.ret(0);
    });
    c.hook(0x894f0cf0, [&](Sh4& m) {             // a key-synced LFO's
        const uint32_t l = (m.r[4] - (TN + 0x1da0)) / 0x98;
        if (l < 8) wf(lfoAt(l) + 0x38, sLfo[l]);
        m.ret(0);
    });
    c.hook(0x894ec2b0, [&](Sh4& m) {             // the COSMs' buffers (the pool's slot finder), which the allocator clears
        for (uint32_t i = 0; i < 4; ++i) m.wr32(m.r[5] + 4 * i, kCosmBuf + 0x4000 * sBufNext++);
        m.ret(0);
    });
    c.hook(0x894f6d78, [&](Sh4& m) { sm2 = m.r[0]; m.r[6] = m.r[0]; m.pc += 2; });        // mov r0,r6
    c.hook(0x894f6e5a, [&](Sh4& m) { sm2 = m.r[0]; m.r[6] = m.r[0]; m.pc += 2; });        // mov r0,r6
    c.hook(0x894f6f7a, [&](Sh4& m) { sm2 = m.r[0]; m.r[2] = 0x15; m.pc += 2; });          // mov #0x15,r2
    c.hook(0x894f6da8, [&](Sh4& m) { sm1 = m.r[0]; m.r[9] += 8; m.pc += 2; });            // add #8,r9
    c.hook(0x894f6e86, [&](Sh4& m) { sm1 = m.r[0]; m.r[2] = 0x14; m.pc += 2; });          // mov #0x14,r2
    c.hook(0x894f6fc4, [&](Sh4& m) { sm1 = m.r[0]; m.r[2] = 0x14; m.pc += 2; });          // mov #0x14,r2
    // The tone's number, in the middle of FM's pool: past full scale FM reads other tones'
    // lines, and below tone 0's what lies there, which here is real data (v89).  At 12 a
    // modulator 23 times full scale still reads inside the pool, as the port does
    c.wr32(MODO + 0x3c, (uint32_t)kSTone);
    return 0;
}
#endif
