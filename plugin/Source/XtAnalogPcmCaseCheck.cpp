// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): the PCM tone's case, and its pass.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

bool XtAnalogCheck::pcmCase(int g) {
    const int osc1 = g % 8;                      // 0 off, 1…3 analog, 4…7 PCM
    const PcmWave* wave[2] = { osc1 >= 4 ? &pw[(g / 8 + 3) % kPw] : nullptr, &pw[g % kPw] };
    Case k1 = newCase(false);
    k1.p.wave = (int)(rnd() % 14);
    const bool analog1 = osc1 >= 1 && osc1 <= 3;
    float eOut[9], lOut[3];
    bool atk[2];
    auto drawOutputs = [&] {
        for (uint32_t e = 1; e <= 8; ++e) { eOut[e] = frnd(-1, 1); wf(envAt(e) + 0x4c, eOut[e]); }
        for (uint32_t l = 1; l <= 2; ++l) { lOut[l] = frnd(-1, 1); wf(lfoAt(l) + 0x38, lOut[l]); }
    };
    drawOutputs();
    mtx = 0;
    for (int n = 0; n < 2; ++n) {
        c.write(tb[n], z.data(), 0xd4);
        if (wave[n]) {
            pv[n].W = wave[n];
            pv[n].k = newPcm();
            pv[n].robot = wave[n]->type == 1 && rnd() % 4 == 0;
            if (n == 1 && wave[0] == wave[1]) pv[1].loop = pv[0].loop;   // one wave, one loop
            else {
                XtLoop l;
                if (rnd() % 3 == 0) {                 // its points and modes, as XtSynth's waveLoop gives them
                    const int a = (int)(rnd() % (rnd() & 1 ? 500u : kPwFrames - 2000u)), b = a + 64 + (int)(rnd() % 1800);   // half soon enough to reach in 30 blocks
                    l.on = true;
                    l.fwdMode = l.bwdMode = 1 + (int)(rnd() % 2);
                    l.fwdStart = l.bwdStart = a;
                    l.fwdEnd = l.bwdEnd = b;
                }
                pv[n].loop = l;
                pcmLoop(*wave[n], l);
            }
            pcmInput(pv[n].k, *wave[n], n, pv[n].loop.on, pv[n].robot);
            c.wr32(tb[n], 2u);                    // the kind of an encode type 1, 3 or 5 (0x894e2d20)
            wf(tb[n] + 0x60, 120.0f);             // the tempo (0x894e2d20): the player's +0x4c, against the header's
            if (!c.call(0x894e2f20, { P, tb[n] }, sp)) { std::fprintf(stderr, "pcm converter: %s\n", c.error().c_str()); return false; }
        } else if (n == 0 && analog1) {
            oscIdx = 0;
            writeInput(k1);
            c.wr32(tb[0], 3u);
            if (!c.call(0x894e1920, { P, tb[0] }, sp)) { std::fprintf(stderr, "converter: %s\n", c.error().c_str()); return false; }
        } else c.wr32(tb[n], 0u);
        if (!c.call(0x894f7070, { TN, tb[n], (uint32_t)n }, sp)) { std::fprintf(stderr, "binding: %s\n", c.error().c_str()); return false; }
    }
    const uint32_t ampEnv[2] = { 4, 8 };
    for (int n = 0; n < 2; ++n) {
        atk[n] = rnd() & 1;
        wf(envAt(ampEnv[n]) + 0x1c, atk[n] ? 25.0f : 0.0f); wf(envAt(ampEnv[n]) + 0x2c, 0.0f);
    }
    auto targetsOf = [&](int n, float& A, float& F, float& w, float& e_, float& gt, bool start) {
        const PcmKnobs& k = pv[n].k;
        const uint32_t e = (uint32_t)n * 4;
        const float l = lOut[n + 1];
        A = xtPitchTarget(xtPitchCents(k.key, k.coarse, k.kf, k.fine, k.orig, pv[n].robot), eOut[e + 1], xtPitchDepthCents((float)k.pEnv), l,
                          xtPitchDepthCents((float)k.pLfo), xtPitchRatio(k.pitch));
        F = xtOscFormantRatio(xtOscFormant(k.formant, k.formantKf, k.key), eOut[e + 3], xtOscFormantEnvDepth(k.fEnv), l, xtOscFormantLfoDepth(k.fLfo));
        w = xtOscWalk(xtOscTime(k.time, k.offset, k.timeKf, k.key), eOut[e + 2], xtOscTimeEnvDepth(k.tEnv), l, xtOscTimeLfoDepth(k.tLfo));
        e_ = xtOscEnergy(k.energy);
        gt = xtOscGainTarget(xtOscGain(k.gainDb), xtOscLevel(k.level, k.levelKf, k.key, xtVelGain(k.vel, k.velSens, k.velCurve)),
                             start && atk[n] ? 0.0f : eOut[e + 4], l, xtOscLevelLfoDepth(k.levelLfo));
    };
    auto valuesSame = [&](int n, const char* where, int blk) {
        const PcmVoice& s = pv[n];
        const uint32_t Vn = tv[n];
        const float fw[5] = { f32(Vn + 0x144), f32(Vn + 0x148), f32(Vn + 0x14c), f32(Vn + 0x150), f32(Vn + 0x154) };
        const float po[5] = { s.curA, s.curF, s.curG, s.curWalk, s.curGain };
        static const char* name[5] = { "ratio", "formant", "energy", "walk", "gain" };
        bool ok = true;
        for (int i = 0; i < 5; ++i)
            if (!same(fw[i], po[i])) {
                if (pd < 12) std::printf("  pcm %d.%d %s osc %d type %d: %s fw %.9g port %.9g\n", g, blk, where, n + 1, s.W->type, name[i], fw[i], po[i]);
                ok = false;
            }
        return ok;
    };
    XtAnalogBlock pb1;
    for (int n = 0; n < 2; ++n) {
        if (n == 0 && analog1) {
            oscIdx = 0;
            pb1 = portBlock(k1);
            // the port's oscillator keeps its own state across notes; the firmware's has
            // the players' fields in the same words, so an analog note after a PCM one
            // starts from what the player left (not modelled: the OSC Type changed
            // between notes).  Here it starts from the port's.
            for (const Field& f : floats(to[0])) wf(V1 + f.off, f.v);
            c.wr32(V1 + 0x1dc, to[0].flags()); c.wr32(V1 + 0x244, to[0].noiseState()); c.wr8(V1 + 0x248, (uint8_t)to[0].noiseHold());
            c.wr32(V1 + 0x1e8, (uint32_t)to[0].hqFalling()); c.wr32(V1 + 0x278, (uint32_t)to[0].fbWrite());
        }
        if (!c.call(0x894f21c0, { tv[n], tb[n], 0 }, sp)) { std::fprintf(stderr, "voice setup: %s\n", c.error().c_str()); return false; }
        if ((c.rd32(tv[n] + 0x960) != 0) != (wave[n] && wave[n]->ch == 2) && pd++ < 12)
            std::printf("  pcm %d: osc %d stereo flag %u\n", g, n + 1, c.rd32(tv[n] + 0x960));
        if (!wave[n]) {
            if (n == 0 && analog1) {
                const float ratio = xtPitchTarget(f32(V1 + 8), eOut[1], f32(V1 + 0x1c), lOut[1], f32(V1 + 0x34), f32(V1 + 0xc));
                const float gt = xtOscGainTarget(f32(V1 + 0x5c), f32(V1 + 0x54), eOut[4], lOut[1], f32(V1 + 0x58));
                const float g0 = xtOscGainTarget(f32(V1 + 0x5c), f32(V1 + 0x54), atk[0] ? 0.0f : eOut[4], lOut[1], f32(V1 + 0x58));
                to[0].noteOn(pb1, ratio, gt, g0, eOut[3], eOut[2], lOut[1], shared);
                ++pn;
                if (!fieldsSame(0) && pd++ < 12) std::printf("  pcm %d analog note-on\n", g);
            }
            continue;
        }
        PcmVoice& s = pv[n];
        float gt, g0, ign[4];
        targetsOf(n, s.curA, s.curF, s.curWalk, s.curG, gt, false);
        targetsOf(n, ign[0], ign[1], ign[2], ign[3], g0, true);
        s.curGain = gt;
        if (s.W->type == 1) {
            s.solo.setRobot(s.robot);
            s.solo.setLoop(s.loop);
            s.solo.noteOn(s.W->plan, s.curA, s.curF, s.curWalk, s.curG);
            s.solo.resetGain(g0);
            s.solo.setGain(gt);
        } else {
            s.mb.setLoop(s.loop);
            if (!s.mb.noteOn(s.W->w, s.W->type, s.curA, s.curWalk)) { std::fprintf(stderr, "pcm: port note-on\n"); return false; }
            s.mb.setGainXt(g0, true);
            s.mb.setGainXt(gt);
        }
        ++pn;
        if (!valuesSame(n, "note-on", 0)) ++pd;
    }
    // the MOD: off, or on some notes RING, FM, ENV RING or OSC SYNC with OSC 2's PCM as its modulator, as
    // the tone's note-on: the MOD before the installs, the chooser after
    const bool modOn = g % 8 == 2 || g % 8 == 6;
    XtModBlock pmb;                              // holding what the firmware's holds
    pmb.type = c.rd32(MB); pmb.a = f32(MB + 4); pmb.b = f32(MB + 8); pmb.c = f32(MB + 0xc);
    if (!modConvert(modOn ? modParams(g % 8 == 2 ? 1 : g % 16 == 6 ? 2 : g % 32 == 14 ? 3 : 4) : XtModParams{}, MB, pmb)
        || !c.call(0x894f1b00, { MODO, MB, c.rd32(V1 + 0x960), c.rd32(V2 + 0x960) }, sp)) { std::fprintf(stderr, "MOD: %s\n", c.error().c_str()); return false; }
    XtMod& pMod = toneMod;                       // the same object note after note, as MODO is
    // the flags as XtSynth gives them: a stereo wave's
    pMod.noteOn(pmb, wave[0] && wave[0]->ch == 2, wave[1]->ch == 2, analog1, *modPool, 0);
    for (int n = 0; n < 2; ++n)
        if (!c.call(0x894f2010, { tv[n] }, sp)) { std::fprintf(stderr, "install: %s\n", c.error().c_str()); return false; }
    if (!c.call(0x894f1d90, { MODO, c.rd32(V1) == 3 ? 1u : 0u }, sp)) { std::fprintf(stderr, "MOD: %s\n", c.error().c_str()); return false; }
    if ((!modSame(MODO, pMod) || c.rd32(MODO + 0x50) != pMod.routine()) && pd++ < 12)
        std::printf("  pcm %d: MOD at note-on: type %u/%u stereo %u/%u routine %08x/%08x\n", g, c.rd32(MODO), pMod.type(), c.rd32(MODO + 0x38), pMod.stereoCode(), c.rd32(MODO + 0x50), pMod.routine());
    const int nBlocks = g % 16 == 9 ? 420 : 30;  // some reach the end of the wave
    for (int blk = 0; blk < nBlocks; ++blk) {
        if (blk % 5 == 4) {
            drawOutputs();
            for (int n = 0; n < 2; ++n) {
                if (wave[n] && blk % 10 == 9) {      // a new Energy, as a new block leaves it at +0x18
                    pv[n].k.energy = (int)(rnd() % 128);
                    wf(tv[n] + 0x18, xtOscEnergy(pv[n].k.energy));
                }
                if (!c.call(0x894f2090, { tv[n], 1 }, sp)) { std::fprintf(stderr, "update: %s\n", c.error().c_str()); return false; }
                if (wave[n]) {
                    PcmVoice& s = pv[n];
                    float A, F, w, e_, gt;
                    targetsOf(n, A, F, w, e_, gt, false);
                    s.curA = xtOscSmooth(s.curA, A); s.curF = xtOscSmooth(s.curF, F); s.curG = xtOscSmooth(s.curG, e_);
                    s.curWalk = xtOscSmooth(s.curWalk, w); s.curGain = xtOscSmooth(s.curGain, gt);
                    if (s.W->type == 1) { s.solo.setRates(s.curA, s.curF, s.curWalk); s.solo.setEnergy(s.curG); s.solo.setGain(s.curGain); }
                    else { s.mb.setRates(s.curA, s.curWalk); s.mb.setGainXt(s.curGain); }
                    ++pn;
                    if (!valuesSame(n, "update", blk)) ++pd;
                } else if (n == 0 && analog1) {
                    const float ratio = xtPitchTarget(f32(V1 + 8), eOut[1], f32(V1 + 0x1c), lOut[1], f32(V1 + 0x34), f32(V1 + 0xc));
                    const float gt = xtOscGainTarget(f32(V1 + 0x5c), f32(V1 + 0x54), eOut[4], lOut[1], f32(V1 + 0x58));
                    to[0].update(pb1, ratio, gt, eOut[3], eOut[2], lOut[1]);
                    ++pn;
                    if (!fieldsSame(0) && pd++ < 12) std::printf("  pcm %d.%d analog update\n", g, blk);
                }
            }
        }
        mask2 = 0xdeadbeef;
        if (!c.call(0x894f6d40, { TN, BUF }, sp)) {
            if (c.error().find("read") == std::string::npos) { std::fprintf(stderr, "pcm %d.%d render: %s\n", g, blk, c.error().c_str()); return false; }
            ++pOut2;
            break;
        }
        if (mask2 != 0 && pm2++ < 6) std::printf("  pcm %d.%d: OSC 2's mask %08x\n", g, blk, mask2);
        // OSC 2, then OSC 1, in the XT's units, as XtSynth's mix takes them
        float l[2][64] = {};
        for (int n = 1; n >= 0; --n) {
            if (wave[n]) {
                PcmVoice& s = pv[n];
                if (s.W->type == 1) s.solo.renderXt(l[n], 32);
                else s.mb.block(l[n]);
                ++pByType[(s.W->type == 1 ? 4 : s.W->type == 3 ? 0 : 2) + (s.W->ch - 1)];
            } else if (n == 0 && analog1) {
                to[0].process(l[0], 0, l[1]);                 // a PCM OSC 2's mask is 0: nothing to sync to
                if (!fieldsSame(0) && pd++ < 12) std::printf("  pcm %d.%d analog state\n", g, blk);
            }
        }
        float mix[64];
        std::copy(l[0], l[0] + 64, mix);
        if (modOn) pMod.process(mix, mix, l[1]);
        else xtAnalogMix(mix, l[1]);
        if (!modSame(MODO, pMod) && pd++ < 12) std::printf("  pcm %d.%d: MOD state\n", g, blk);
        ++pbl;
        int firstBad = -1;
        for (int i = 0; i < 64; ++i) {
            const float f1 = f32(kBuf1 + 4 * (uint32_t)i), f2 = f32(kBuf2 + 4 * (uint32_t)i), fm = f32(kBufMix + 4 * (uint32_t)i);
            pMax = std::max(pMax, (double)std::fabs(fm) / 2147483648.0);
            if ((!same(f1, l[0][i]) || !same(f2, l[1][i]) || !same(fm, mix[i])) && firstBad < 0) firstBad = i;
            // the firmware's own sum, whatever the players
            const float sum = add(f1, f2);
            if (!modOn && !same(sum, fm) && pm++ < 6) std::printf("  pcm %d.%d mix %d: fw %.9g, its buffers sum %.9g\n", g, blk, i, fm, sum);
        }
        if (firstBad >= 0 && pb++ < 12) {
            const uint32_t i = (uint32_t)firstBad;
            std::printf("  pcm %d.%d osc1 %s osc2 type %d ch %d: first difference at %d: osc1 %.9g/%.9g osc2 %.9g/%.9g mix %.9g/%.9g\n", g, blk,
                        wave[0] ? "pcm" : analog1 ? "analog" : "off", wave[1]->type, wave[1]->ch, firstBad, f32(kBuf1 + 4 * i), l[0][i], f32(kBuf2 + 4 * i), l[1][i],
                        f32(kBufMix + 4 * i), mix[i]);
        }
    }
    for (int n = 0; n < 2; ++n) {
        if (!c.call(0x894f1fd0, { tv[n] }, sp)) { std::fprintf(stderr, "stop: %s\n", c.error().c_str()); return false; }
        if (n == 0 && analog1) to[0].release();
    }
    return true;
}

int XtAnalogCheck::pcm() {
    for (int g = 0; g < nPcm; ++g)
        if (!pcmCase(g)) return 1;
    std::printf("pcm tone: %d cases, %ld note-ons and updates, %ld different; %ld blocks, %ld different; mix of the firmware's buffers %ld different (peak %.4g); %ld notes left off, a read outside memory; %ld band reads far from their wave\n",
                nPcm, pn, pd, pbl, pb, pm, pMax, pOut2, bandReads.far);
    std::printf("pcm tone blocks by OSC wave: backing mono %ld stereo %ld, ensemble mono %ld stereo %ld, solo mono %ld stereo %ld\n",
                pByType[0], pByType[1], pByType[2], pByType[3], pByType[4], pByType[5]);
    std::printf("pcm tone: OSC 2's mask not 0 in %ld blocks\n", pm2);
    bad += pd + pb + pm + pm2;
    return 0;
}
#endif
