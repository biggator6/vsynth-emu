// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): the tone's case.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

bool XtAnalogCheck::toneCase(int g) {
    Case k[2] = { newCase(false), newCase(false) };
    bool on[2] = { true, true };
    if (g % 8 == 5) on[0] = false;           // OSC 1 off, OSC 2 alone
    if (g % 8 == 6) on[1] = false;           // OSC 2 off
    for (int n = 0; n < 2; ++n) {
        k[n].p.wave = (int)(rnd() % 13);
        if (xmodPass) k[n].p.wave = n == 0 || g % 4 == 2 ? 13 : (int)(rnd() % 14);
        if (modType >= 0) k[n].p.wave = (int)(rnd() % 14);   // X-MOD would clear OSC 2's output before the MOD reads it
        if (k[n].p.wave >= 11 || rnd() % 3 == 0) k[n].p.detune = (int)(rnd() % 127) - 63;
        if (k[n].p.wave <= 10 && rnd() % 3 == 0) { k[n].p.subOctave = 1 + (int)(rnd() % 3); k[n].p.subLevel = (int)(rnd() % 128); }
    }
    if (g % 8 == 3) k[0].p.wave = k[1].p.wave = 12;          // both on FEEDBACK-OSC: two lines from one voice
    if (g % 8 == 4) k[0].p.wave = k[1].p.wave = 11;          // both on SUPER-SAW: the counter, OSC 1 then 2
    if (g % 16 == 3) {                                       // the eighteen lines all taken: both voices share line 0
        for (int i = 0; i < XtAnalogShared::kLines; ++i) { c.wr8(kFbFlags + (uint32_t)i, 1); shared.lineUsed[i] = 1; }
    }
    float eOut[9], lOut[3];
    bool atk[2];
    auto drawOutputs = [&] {
        for (uint32_t e = 1; e <= 8; ++e) { eOut[e] = frnd(-1, 1); wf(envAt(e) + 0x4c, eOut[e]); }
        for (uint32_t l = 1; l <= 2; ++l) { lOut[l] = frnd(-1, 1); wf(lfoAt(l) + 0x38, lOut[l]); }
    };
    drawOutputs();
    mtx = 0;
    // the blocks, then the binding and note-ons as the tone's note-on runs them
    for (int n = 0; n < 2; ++n) {
        oscIdx = n;
        writeInput(k[n]);
        // the depths the note's pitch and level follow: the OSC's own envelope and LFO
        c.wr8(P + 0xc, (uint8_t)(int8_t)((int)(rnd() % 127) - 63)); c.wr8(P + 0x10, (uint8_t)(int8_t)((int)(rnd() % 127) - 63));
        c.wr8(P + 0x11, (uint8_t)(int8_t)((int)(rnd() % 127) - 63)); c.wr8(P + 0x20, (uint8_t)(int8_t)((int)(rnd() % 127) - 63));
        c.write(tb[n], z.data(), 0xd4);
        c.wr32(tb[n], on[n] ? 3u : 0u);
        if (on[n] && !c.call(0x894e1920, { P, tb[n] }, sp)) { std::fprintf(stderr, "converter: %s\n", c.error().c_str()); return false; }
        if (!c.call(0x894f7070, { TN, tb[n], (uint32_t)n }, sp)) { std::fprintf(stderr, "binding: %s\n", c.error().c_str()); return false; }
    }
    oscIdx = 0;
    const uint32_t ampEnv[2] = { 4, 8 };
    for (int n = 0; n < 2; ++n) {
        atk[n] = rnd() & 1;
        wf(envAt(ampEnv[n]) + 0x1c, atk[n] ? 25.0f : 0.0f); wf(envAt(ampEnv[n]) + 0x2c, 0.0f);
    }
    auto ratioOf = [&](int n) {
        const uint32_t Vn = tv[n], e = (uint32_t)n * 4;
        return xtPitchTarget(f32(Vn + 8), eOut[e + 1], f32(Vn + 0x1c), lOut[n + 1], f32(Vn + 0x34), f32(Vn + 0xc));
    };
    auto gainOf = [&](int n, bool start) {
        const uint32_t Vn = tv[n], e = (uint32_t)n * 4;
        return xtOscGainTarget(f32(Vn + 0x5c), f32(Vn + 0x54), start && atk[n] ? 0.0f : eOut[e + 4], lOut[n + 1], f32(Vn + 0x58));
    };
    XtAnalogBlock pb[2];
    // the OSC SYNC pass: the block before the voices, as the tone's note-on's rule reads it.  Now
    // and then a note of another Type after an OSC SYNC note: the flag stays set
    const int mt = modType == 4 && g % 4 == 3 ? (int)(rnd() % 2) : modType;
    if (modType == 4 && !modConvert(modParams(mt), MB, toneB)) { std::fprintf(stderr, "MOD: %s\n", c.error().c_str()); return false; }
    for (int n = 0; n < 2; ++n) {
        oscIdx = n;
        pb[n] = portBlock(k[n]);
        oscIdx = 0;
        if (modType == 4 && n == 1 && c.rd32(MB) == 4 && c.rd32(tb[1]) == 3 && c.rd32(tb[1] + 0x80) == 10) {   // 0x894f6148: LA-SAW to SAW
            c.wr32(tb[1] + 0x80, 2);
            pb[1].code = 2;
            ++modLaSaw;
        }
        if (!c.call(0x894f21c0, { tv[n], tb[n], 0 }, sp)) { std::fprintf(stderr, "voice setup: %s\n", c.error().c_str()); return false; }
        if (!on[n]) { to[n].setRatio(1.0f); continue; }      // the note-on of an OSC that is off (0x894f2f80, kind 0)
        const uint32_t e = (uint32_t)n * 4;
        to[n].noteOn(pb[n], ratioOf(n), gainOf(n, false), gainOf(n, true), eOut[e + 3], eOut[e + 2], lOut[n + 1], shared);
        ++tn_;
        if (!fieldsSame(n) && tb_++ < 8) std::printf("  tone %d note-on osc %d wave %d\n", g, n + 1, k[n].p.wave);
    }
    if (!toneLines() && tl_++ < 4) std::printf("  tone %d note-on: lines differ\n", g);
    if (modType < 0) {
    c.write(MI, z.data(), 0x10);
    if (!c.call(0x894e0920, { MI, MB }, sp) || c.rd32(MB) != 0 || !same(f32(MB + 4), 1.0f) || !same(f32(MB + 8), 1.0f)) {
        std::fprintf(stderr, "MOD off: type %u, gains %.9g %.9g\n", c.rd32(MB), f32(MB + 4), f32(MB + 8));
        return false;
    }
    for (int n = 0; n < 2; ++n)
        if (!c.call(0x894f2010, { tv[n] }, sp)) { std::fprintf(stderr, "install: %s\n", c.error().c_str()); return false; }
    if (!c.call(0x894f1b00, { MODO, MB, c.rd32(V1 + 0x960), c.rd32(V2 + 0x960) }, sp)
        || !c.call(0x894f1d90, { MODO, c.rd32(V1) == 3 ? 1u : 0u }, sp)) { std::fprintf(stderr, "MOD: %s\n", c.error().c_str()); return false; }
    if (c.rd32(MODO + 0x50) != 0x89527d80) { std::fprintf(stderr, "MOD: routine %08x\n", c.rd32(MODO + 0x50)); return false; }
    } else {                                 // as the tone's note-on: the MOD before the installs, the chooser after
        if ((modType != 4 && !modConvert(modParams(modType), MB, toneB))
            || !c.call(0x894f1b00, { MODO, MB, c.rd32(V1 + 0x960), c.rd32(V2 + 0x960) }, sp)) { std::fprintf(stderr, "MOD: %s\n", c.error().c_str()); return false; }
        toneMod.noteOn(toneB, false, false, on[0], *modPool, 0);
        for (int n = 0; n < 2; ++n)
            if (!c.call(0x894f2010, { tv[n] }, sp)) { std::fprintf(stderr, "install: %s\n", c.error().c_str()); return false; }
        if (!c.call(0x894f1d90, { MODO, c.rd32(V1) == 3 ? 1u : 0u }, sp)) { std::fprintf(stderr, "MOD: %s\n", c.error().c_str()); return false; }
        ++tn_;
        if ((!modSame(MODO, toneMod) || c.rd32(MODO + 0x50) != toneMod.routine()) && tb_++ < 8)
            std::printf("  tone %d mod note-on type %u/%u stereo %u/%u routine %08x/%08x\n", g, c.rd32(MODO), toneMod.type(), c.rd32(MODO + 0x38), toneMod.stereoCode(), c.rd32(MODO + 0x50), toneMod.routine());
    }
    for (int blk = 0; blk < 24; ++blk) {
        if (modType >= 0 && blk % 7 == 3) {   // a new block on the held note
            if (!modConvert(modParams((int)(rnd() % 5)), MB, toneB) || !c.call(0x894f1c60, { MODO, MB }, sp)) { std::fprintf(stderr, "MOD update: %s\n", c.error().c_str()); return false; }
            toneMod.setBlock(toneB);
            ++tn_;
            if (!modSame(MODO, toneMod) && tb_++ < 8) std::printf("  tone %d.%d mod update\n", g, blk);
        }
        if (blk % 5 == 4) {
            drawOutputs();
            for (int n = 0; n < 2; ++n) {
                if (!c.call(0x894f2090, { tv[n], 1 }, sp)) { std::fprintf(stderr, "update: %s\n", c.error().c_str()); return false; }
                if (!on[n]) continue;
                const uint32_t e = (uint32_t)n * 4;
                to[n].update(pb[n], ratioOf(n), gainOf(n, false), eOut[e + 3], eOut[e + 2], lOut[n + 1]);
                ++tn_;
                if (!fieldsSame(n) && tb_++ < 8) std::printf("  tone %d.%d update osc %d wave %d\n", g, blk, n + 1, k[n].p.wave);
            }
        }
        if (blk % 6 == 2)                    // each phase exactly on a breakpoint, or on 0
            for (int n = 0; n < 2; ++n) {
                if (!on[n] || k[n].p.wave == 8 || k[n].p.wave == 6 || k[n].p.wave == 7) continue;
                if (k[n].p.wave == 13 && rnd() % 2) {   // the sample that lands on 1, with OSC 2's output small enough
                    float p = sub(1.0f, mul(to[n].ratio(), K(0x3ba377ed)));
                    wf(tv[n] + 0x1d4, p); to[n].setPhase(p);
                    continue;
                }
                float pts[9];
                const int m = to[n].breakpoints(pts);
                pts[m] = 0.0f;
                const float p = pts[rnd() % (uint32_t)(m + 1)];
                if (p >= 0.0f && 1.0f > p) { wf(tv[n] + 0x1d4, p); to[n].setPhase(p); }
            }
        mask1 = mask2 = 0xdeadbeef;
        if (!c.call(0x894f6d40, { TN, BUF }, sp)) { std::fprintf(stderr, "render: %s\n", c.error().c_str()); return false; }
        float l[2][64] = {};
        uint32_t pm[2] = {};
        if (on[1]) pm[1] = to[1].process(l[1]);
        uint32_t syncIn = 0;                 // the render: OSC 2's mask, only while the MOD's flag is set
        if (modType >= 0 && toneMod.syncOn()) { syncIn = pm[1]; toneMod.setMask(pm[1]); if (syncIn) ++modSyncBlocks; }
        if (on[0]) pm[0] = to[0].process(l[0], syncIn, l[1]);
        float mix[64];
        std::copy(l[0], l[0] + 64, mix);
        if (modType >= 0) {                  // what the MOD is given: the check is no use on zeros
            float pk = 0;
            for (int i = 0; i < 64; ++i) pk = std::fmax(pk, std::fabs(l[1][i]));
            if (pk > 0) ++modL2Blocks;
            modL2Max = std::fmax(modL2Max, pk);
        }
        if (modType >= 0) toneMod.process(mix, mix, l[1]);
        else xtAnalogMix(mix, l[1]);
        for (int n = 0; n < 2; ++n) if (on[n]) ++waveBlocks[k[n].p.wave];
        if ((mask1 != pm[0] || mask2 != pm[1]) && tm_++ < 4) std::printf("  tone %d.%d masks: fw %08x %08x, port %08x %08x\n", g, blk, mask1, mask2, pm[0], pm[1]);
        bool ok = fieldsSame(0) && fieldsSame(1);
        int bad_i = -1;
        for (int i = 0; i < 64 && bad_i < 0; ++i)
            if (!same(f32(kBuf1 + 4 * (uint32_t)i), l[0][i]) || !same(f32(kBuf2 + 4 * (uint32_t)i), l[1][i]) || !same(f32(kBufMix + 4 * (uint32_t)i), mix[i])) bad_i = i;
        ok = ok && bad_i < 0 && (modType < 0 || (modSame(MODO, toneMod) && (int)c.rd32(MODO + 0x30) == toneMod.writeIndex() && (modType != 2 || modLinesSame(0))));
        if (!ok && tb_++ < 8) {
            std::printf("  tone %d.%d waves %d %d on %d %d: first difference at %d", g, blk, k[0].p.wave, k[1].p.wave, on[0], on[1], bad_i);
            if (bad_i >= 0)
                std::printf(": osc1 %.9g/%.9g osc2 %.9g/%.9g mix %.9g/%.9g", f32(kBuf1 + 4 * (uint32_t)bad_i), l[0][bad_i], f32(kBuf2 + 4 * (uint32_t)bad_i), l[1][bad_i],
                            f32(kBufMix + 4 * (uint32_t)bad_i), mix[bad_i]);
            std::printf("\n");
        }
        if (blk % 8 == 7 && !toneLines() && tl_++ < 4) std::printf("  tone %d.%d: lines differ\n", g, blk);
    }
    // the tone's stop, OSC 1 then 2 (0x894f1fd0): their lines free
    for (int n = 0; n < 2; ++n) {
        if (!c.call(0x894f1fd0, { tv[n] }, sp)) { std::fprintf(stderr, "stop: %s\n", c.error().c_str()); return false; }
        if (on[n]) to[n].release();
    }
    if (!toneLines() && tl_++ < 4) std::printf("  tone %d stop: lines differ\n", g);
    if (g % 16 == 3)                         // the lines given back
        for (int i = 0; i < XtAnalogShared::kLines; ++i) { c.wr8(kFbFlags + (uint32_t)i, 0); shared.lineUsed[i] = 0; }
    return true;
}
#endif
