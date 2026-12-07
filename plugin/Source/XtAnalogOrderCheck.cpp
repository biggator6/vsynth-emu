// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): the order of the tone's note-ons, and X-MOD.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

bool XtAnalogCheck::orderCase(int g) {
    static const int pairs[6][2] = { { 11, 11 }, { 12, 12 }, { 11, 12 }, { 12, 11 }, { 0, 11 }, { 12, 0 } };
    Case k[2] = { newCase(false), newCase(false) };
    for (int n = 0; n < 2; ++n) { k[n].p.wave = pairs[g % 6][n]; k[n].p.detune = (int)(rnd() % 127) - 63; }
    bool on[2] = { true, true };
    if (modType >= 0) {                      // any waveform, an OSC sometimes off
        for (int n = 0; n < 2; ++n) { k[n].p.wave = (int)(rnd() % 14); on[n] = rnd() % 8 != 0; }
    }
    if (g % 12 == 7)                         // the eighteen lines all taken
        for (int i = 0; i < XtAnalogShared::kLines; ++i) { c.wr8(kFbFlags + (uint32_t)i, 1); shared.lineUsed[i] = 1; }
    c.write(TB, std::vector<uint8_t>(0x800, 0).data(), 0x800);
    c.wr32(TB + 4, 0xffffffffu);             // no wave
    for (uint32_t i = 1; i < 8; ++i) c.wr32(TB + 0x24 + (i << 5) + 0x10, 1);   // every LFO key-synced
    mtx = 0;
    const uint32_t oscBlock[2] = { TB + 0x434, TB + 0x508 };
    for (int n = 0; n < 2; ++n) {
        oscIdx = n;
        writeInput(k[n]);
        c.wr32(oscBlock[n], on[n] ? 3u : 0u);
        if (on[n] && !c.call(0x894e1920, { P, oscBlock[n] }, sp)) { std::fprintf(stderr, "converter: %s\n", c.error().c_str()); return false; }
    }
    if (modType >= 0) {
        toneB = XtModBlock();
        if (!modConvert(modParams(modType), TB + 0x5dc, toneB)) { std::fprintf(stderr, "MOD: %s\n", c.error().c_str()); return false; }
        // LA-SAW on OSC 2 under OSC SYNC, with a band of cases, and on OSC 1 too, where the rule does not reach
        if (modType == 4 && g % 3 == 0) {
            for (int n = 0; n < 2; ++n) {
                k[n].p.wave = 9;
                oscIdx = n;
                writeInput(k[n]);
                c.wr32(oscBlock[n], on[n] ? 3u : 0u);
                if (on[n] && !c.call(0x894e1920, { P, oscBlock[n] }, sp)) { std::fprintf(stderr, "converter: %s\n", c.error().c_str()); return false; }
            }
            oscIdx = 0;
        }
    } else {
    c.write(MI, z.data(), 0x10);
    if (!c.call(0x894e0920, { MI, TB + 0x5dc }, sp)) { std::fprintf(stderr, "MOD off: %s\n", c.error().c_str()); return false; }
    }
    c.wr32(0x89f91c50, 0); c.wr32(0x89f91c54, 0); c.wr32(0x89fa9094, 0);       // the lists of sounding tones
    if (!c.call(0x894f5e60, { TN, TB }, sp)) { std::fprintf(stderr, "tone note-on: %s\n", c.error().c_str()); return false; }
    ++on_;
    const int order[2] = { 0, 1 };
    for (int n : order) {
        oscIdx = n;
        XtAnalogBlock pb = portBlock(k[n]);
        oscIdx = 0;
        if (modType == 4 && n == 1 && on[1] && toneB.type == 4 && pb.code == 10) { pb.code = 2; ++modLaSaw; }
        if (!on[n]) { to[n].setRatio(1.0f); continue; }
        const uint32_t Vn = tv[n], e = (uint32_t)n * 4, lf = lfoAt((uint32_t)n + 1) + 0x38;
        const float eFat = f32(envAt(e + 3) + 0x4c), ePw = f32(envAt(e + 2) + 0x4c), ePitch = f32(envAt(e + 1) + 0x4c), eAmp = f32(envAt(e + 4) + 0x4c), l = f32(lf);
        const float ratio = xtPitchTarget(f32(Vn + 8), ePitch, f32(Vn + 0x1c), l, f32(Vn + 0x34), f32(Vn + 0xc));
        // the amp envelope's times are 0 here: the start is its output
        const float gain = xtOscGainTarget(f32(Vn + 0x5c), f32(Vn + 0x54), eAmp, l, f32(Vn + 0x58));
        to[n].noteOn(pb, ratio, gain, gain, eFat, ePw, l, shared);
    }
    if (modType >= 0) toneMod.noteOn(toneB, false, false, on[0], *modPool, 0);
    const bool modOk = modType < 0 || (modSame(MODO, toneMod) && c.rd32(MODO + 0x50) == toneMod.routine() && (modType != 2 || modLinesSame(0)));
    const bool ok = fieldsSame(0) && fieldsSame(1) && toneLines() && same(f32(kSsCount), shared.superSaw) && modOk;
    if (!ok && oo++ < 6) std::printf("  order %d waves %d %d: lines %d counter %.9g/%.9g mod %d type %u/%u stereo %u/%u routine %08x/%08x\n", g, k[0].p.wave, k[1].p.wave, toneLines(), f32(kSsCount), shared.superSaw, modOk, c.rd32(MODO), toneMod.type(), c.rd32(MODO + 0x38), toneMod.stereoCode(), c.rd32(MODO + 0x50), toneMod.routine());
    for (int n = 0; n < 2; ++n) {
        if (!c.call(0x894f1fd0, { tv[n] }, sp)) { std::fprintf(stderr, "stop: %s\n", c.error().c_str()); return false; }
        if (on[n]) to[n].release();
    }
    if (g % 12 == 7)
        for (int i = 0; i < XtAnalogShared::kLines; ++i) { c.wr8(kFbFlags + (uint32_t)i, 0); shared.lineUsed[i] = 0; }
    if (modType >= 0) { c.wr32(0x89f91c50, 0); c.wr32(0x89f91c54, 0); c.wr32(0x89fa9094, 0); }   // the lists sit just outside FM's lines
    return true;
}

bool XtAnalogCheck::xmCase(int g) {
    const int n = g % 4 == 3 ? 1 : 0;
    const uint32_t Vn = tv[n], Bn = tb[n], e = (uint32_t)n * 4;
    XtAnalogOsc& o = to[n];
    Case k = newCase(false);
    k.p.wave = 13;
    k.p.detune = (int)(rnd() % 127) - 63;
    k.p.subOctave = (int)(rnd() % 4);                 // it has no sub oscillator
    if (g % 8 == 1) { k.p.fat = 0; k.p.fatKf = k.p.fatEnv = k.p.fatLfo = 0; }
    if (g % 8 == 2) { k.p.fat = 127; k.p.fatKf = k.p.fatEnv = k.p.fatLfo = 0; }
    if (g % 8 == 4) { k.p.pw = 63; k.p.pwKf = k.p.pwEnv = k.p.pwLfo = 0; }      // the deepest
    if (g % 8 == 5) { k.p.pw = -63; k.p.pwKf = k.p.pwEnv = k.p.pwLfo = 0; }     // none, the index below 2
    float eOut[9], lOut[3];
    auto drawOutputs = [&] {
        for (uint32_t i = 1; i <= 8; ++i) { eOut[i] = frnd(-1, 1); wf(envAt(i) + 0x4c, eOut[i]); }
        for (uint32_t l = 1; l <= 2; ++l) { lOut[l] = frnd(-1, 1); wf(lfoAt(l) + 0x38, lOut[l]); }
    };
    drawOutputs();
    mtx = 0;
    oscIdx = n;
    writeInput(k);
    const XtAnalogBlock b = portBlock(k);
    oscIdx = 0;
    c.write(Bn, z.data(), 0xd4);
    c.wr32(Bn, 3u);
    if (!c.call(0x894e1920, { P, Bn }, sp) || !c.call(0x894f7070, { TN, Bn, (uint32_t)n }, sp)) { std::fprintf(stderr, "x-mod: %s\n", c.error().c_str()); return false; }
    const bool atk = rnd() & 1;
    wf(envAt(e + 4) + 0x1c, atk ? 25.0f : 0.0f); wf(envAt(e + 4) + 0x2c, 0.0f);
    if (!c.call(0x894f21c0, { Vn, Bn, 0 }, sp)) { std::fprintf(stderr, "x-mod setup: %s\n", c.error().c_str()); return false; }
    auto ratioOf = [&] { return xtPitchTarget(f32(Vn + 8), eOut[e + 1], f32(Vn + 0x1c), lOut[n + 1], f32(Vn + 0x34), f32(Vn + 0xc)); };
    auto gainOf = [&](bool start) { return xtOscGainTarget(f32(Vn + 0x5c), f32(Vn + 0x54), start && atk ? 0.0f : eOut[e + 4], lOut[n + 1], f32(Vn + 0x58)); };
    o.noteOn(b, ratioOf(), gainOf(false), gainOf(true), eOut[e + 3], eOut[e + 2], lOut[n + 1], shared);
    ++xn;
    if (!fieldsSame(n) && xb++ < 6) std::printf("  x-mod %d note-on\n", g);
    if (!c.call(0x894f2010, { Vn }, sp)) { std::fprintf(stderr, "x-mod install: %s\n", c.error().c_str()); return false; }
    if (c.rd32(Vn + 0x96c) != 0x89507b60) { std::fprintf(stderr, "x-mod install: %08x\n", c.rd32(Vn + 0x96c)); return false; }
    for (int blk = 0; blk < 30; ++blk) {
        if (blk % 5 == 4) {
            drawOutputs();
            if (!c.call(0x894f2090, { Vn, 1 }, sp)) { std::fprintf(stderr, "x-mod update: %s\n", c.error().c_str()); return false; }
            o.update(b, ratioOf(), gainOf(false), eOut[e + 3], eOut[e + 2], lOut[n + 1]);
            ++xn;
            if (!fieldsSame(n) && xb++ < 6) std::printf("  x-mod %d.%d update\n", g, blk);
        }
        // the other OSC's output: none, a small tone, full level, far past it, or
        // one channel only
        float mb2[64];
        const int kind = (int)(rnd() % 6);
        const float amp = kind == 1 ? 3.0e7f : kind == 2 ? 2.0e9f : kind == 3 ? 2.0e10f : 0.0f;
        for (int i = 0; i < 64; ++i) mb2[i] = amp * frnd(-1, 1);
        if (kind == 4) for (int i = 0; i < 32; ++i) { mb2[2 * i] = 2.0e9f * frnd(-1, 1); mb2[2 * i + 1] = 0.0f; }
        if (blk % 3 == 1) {                           // the phase on a turn, or a step from 1, or on 0
            float pts[9];
            const int m = o.breakpoints(pts);
            pts[m] = 0.0f;
            pts[m + 1] = sub(1.0f, mul(o.ratio(), K(0x3ba377ed)));
            const float p = pts[rnd() % (uint32_t)(m + 2)];
            wf(Vn + 0x1d4, p); o.setPhase(p);
        }
        if (blk % 7 == 5) {                           // a Pulse Width no note reaches: its move back, and a·d == a, the third copy of the loop
            wf(Vn + 0x1cc, -0.5f); o.setPw(-0.5f);
        }
        if (kind == 5) {                              // the first sample's step landing exactly on 0
            const float p = -mul(o.ratio(), K(0x3ba377ed));
            wf(Vn + 0x1d4, p); o.setPhase(p);
            mb2[0] = mb2[1] = 0.0f;
        }
        c.write(MODB, mb2, sizeof mb2);
        const uint32_t sync = kind != 5 && rnd() % 8 == 0 ? ((uint32_t)rnd() << 16 | rnd()) & ((uint32_t)rnd() << 16 | rnd()) : 0u;
        uint32_t mask = 0;
        if (!c.call(c.rd32(Vn + 0x96c), { BUF, Vn + 0xd4, sync, MODB }, sp, &mask)) { std::fprintf(stderr, "x-mod: %s\n", c.error().c_str()); return false; }
        float lr[64];
        const uint32_t pm = o.process(lr, sync, mb2);
        ++xd;
        if (mask != pm && xm++ < 4) std::printf("  x-mod %d.%d: mask %08x, port %08x\n", g, blk, mask, pm);
        bool ok = fieldsSame(n);
        for (int i = 0; i < 64; ++i) {
            ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]) && c.rd32(MODB + 4 * (uint32_t)i) == 0 && mb2[i] == 0.0f;
            if (blk % 7 != 5) xPeak = std::fmax(xPeak, std::fabs(lr[i]));   // not with the forced Pulse Width: its slope is infinite
        }
        if (!ok && xb++ < 6) {
            int i = 0;
            while (i < 64 && same(f32(BUF + 4 * (uint32_t)i), lr[i])) ++i;
            std::printf("  x-mod %d.%d: first difference at %d: fw %.9g port %.9g; phase %.9g/%.9g\n", g, blk, i, i < 64 ? f32(BUF + 4 * (uint32_t)i) : 0.0f, i < 64 ? lr[i] : 0.0f,
                        f32(Vn + 0x1d4), o.phase());
        }
    }
    return true;
}

int XtAnalogCheck::order() {
    // The order of the note-ons, from the tone's own (0x894f5e60): the whole block
    // but the OSCs' and the MOD's left at zero, the COSM sections, the TVA and the
    // LFOs' note-ons stubbed.  SUPER-SAW's counter and FEEDBACK-OSC's lines go OSC 1
    // then OSC 2.
    for (uint32_t a : { 0x894ee480u, 0x894edf70u, 0x894eef70u, 0x894f5160u, 0x894f50e0u, 0x894f7330u, 0x894f0cf0u })
        c.hook(a, [](Sh4& m) { m.ret(m.r[5]); });
    for (int g = 0; g < nCases / 2; ++g)
        if (!orderCase(g)) return 1;
    std::printf("tone note-on: %ld cases, %ld different\n", on_, oo);
    bad += oo;
    std::printf("tone: %d cases, %ld note-ons and updates\n", nTone, tn_);
    {
        long blocks = 0;
        for (long w : waveBlocks) blocks += w;
        std::printf("tone: %ld oscillator blocks, %ld different; wrap masks %ld different; delay lines %ld different\n", blocks, tb_, tm_, tl_);
    }
    bad += tb_ + tm_ + tl_;
    return 0;
}

int XtAnalogCheck::xmodConverter() {
    // X-MOD.  The converter's case on each OSC; then the voice alone, the routine
    // called with a buffer the check fills, so that the phase lands on each
    // turn, on 1, on 0 and below it; then both voices in the tone, X-MOD on OSC 1
    // reading OSC 2's output through the firmware's own render, and on OSC 2.
    cn = cb = 0;
    if (!converterCases(200000, 13)) return 1;
    std::printf("x-mod converter: %ld cases, %ld different\n", cn, cb);
    bad += cb;
    cn = cb = 0;
    oscIdx = 1;
    if (!converterCases(100000, 13)) return 1;
    oscIdx = 0;
    std::printf("x-mod converter, osc 2: %ld cases, %ld different\n", cn, cb);
    bad += cb;
    return 0;
}

int XtAnalogCheck::xmod() {
    for (int g = 0; g < nCases; ++g)
        if (!xmCase(g)) return 1;
    std::printf("x-mod: %ld note-ons and updates, %ld blocks of 32 frames, %ld different (peak %.4g of 2^31); masks %ld different\n", xn, xd, xb, xPeak / 2147483648.0f, xm);
    bad += xb + xm;
    tb_ = tm_ = tl_ = tn_ = 0;
    for (long& w : waveBlocks) w = 0;
    xmodPass = true;
    for (int g = 0; g < nCases; ++g)
        if (!toneCase(g)) return 1;
    {
        long blocks = 0;
        for (long w : waveBlocks) blocks += w;
        std::printf("x-mod tone: %d cases, %ld oscillator blocks (%ld of X-MOD), %ld different; wrap masks %ld different; delay lines %ld different\n", nCases, blocks, waveBlocks[13], tb_, tm_, tl_);
    }
    bad += tb_ + tm_ + tl_;
    return 0;
}
#endif
