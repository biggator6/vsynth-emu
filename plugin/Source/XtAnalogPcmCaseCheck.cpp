// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): the PCM tone's case and its pass; in steps
// from v680, which share one note's values (pc) by a structured binding, the blocks in XtAnalogPcmBlockCheck.cpp.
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
    pc = PcmCase{};
    pc.g = g;
    pc.osc1 = g % 8;                             // 0 off, 1…3 analog, 4…7 PCM
    pc.wave[0] = pc.osc1 >= 4 ? &pw[(g / 8 + 3) % kPw] : nullptr;
    pc.wave[1] = &pw[g % kPw];
    pc.k1 = newCase(false);
    pc.k1.p.wave = (int)(rnd() % 14);
    pc.analog1 = pc.osc1 >= 1 && pc.osc1 <= 3;
    pc.modOn = g % 8 == 2 || g % 8 == 6;
    pcmDraw();
    return pcmBind() && pcmNoteOns() && pcmModOn() && pcmBlocks() && pcmStop();
}

void XtAnalogCheck::pcmDraw() {
    auto& [g, osc1, wave, k1, analog1, modOn, eOut, lOut, atk, pb1] = pc;
    for (uint32_t e = 1; e <= 8; ++e) { eOut[e] = frnd(-1, 1); wf(envAt(e) + 0x4c, eOut[e]); }
    for (uint32_t l = 1; l <= 2; ++l) { lOut[l] = frnd(-1, 1); wf(lfoAt(l) + 0x38, lOut[l]); }
}

bool XtAnalogCheck::pcmBind() {
    auto& [g, osc1, wave, k1, analog1, modOn, eOut, lOut, atk, pb1] = pc;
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
    return true;
}

XtAnalogCheckRig::PcmTargets XtAnalogCheck::pcmTargets(int n, bool start) {
    auto& [g, osc1, wave, k1, analog1, modOn, eOut, lOut, atk, pb1] = pc;
    const PcmKnobs& k = pv[n].k;
    const uint32_t e = (uint32_t)n * 4;
    const float l = lOut[n + 1];
    PcmTargets t;
    const float cents = xtPitchCents(k.key, k.coarse, k.kf, k.fine, k.orig, pv[n].robot);
    t.ratio = xtPitchTarget(cents, eOut[e + 1], xtPitchDepthCents((float)k.pEnv), l,
                            xtPitchDepthCents((float)k.pLfo), xtPitchRatio(k.pitch));
    t.formant = xtOscFormantRatio(xtOscFormant(k.formant, k.formantKf, k.key), eOut[e + 3],
                                  xtOscFormantEnvDepth(k.fEnv), l, xtOscFormantLfoDepth(k.fLfo));
    t.walk = xtOscWalk(xtOscTime(k.time, k.offset, k.timeKf, k.key), eOut[e + 2],
                       xtOscTimeEnvDepth(k.tEnv), l, xtOscTimeLfoDepth(k.tLfo));
    t.energy = xtOscEnergy(k.energy);
    const float level = xtOscLevel(k.level, k.levelKf, k.key, xtVelGain(k.vel, k.velSens, k.velCurve));
    t.gain = xtOscGainTarget(xtOscGain(k.gainDb), level,
                             start && atk[n] ? 0.0f : eOut[e + 4], l, xtOscLevelLfoDepth(k.levelLfo));
    return t;
}

bool XtAnalogCheck::pcmValuesSame(int n, const char* where, int blk) {
    const int g = pc.g;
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
}

bool XtAnalogCheck::pcmNoteOns() {
    auto& [g, osc1, wave, k1, analog1, modOn, eOut, lOut, atk, pb1] = pc;
    drawAttacks(atk);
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
        const PcmTargets t = pcmTargets(n, false);
        s.curA = t.ratio;
        s.curF = t.formant;
        s.curWalk = t.walk;
        s.curG = t.energy;
        const float gt = t.gain, g0 = pcmTargets(n, true).gain;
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
        if (!pcmValuesSame(n, "note-on", 0)) ++pd;
    }
    return true;
}

// the MOD: off, or on some notes RING, FM, ENV RING or OSC SYNC with OSC 2's PCM as its modulator, as
// the tone's note-on: the MOD before the installs, the chooser after
bool XtAnalogCheck::pcmModOn() {
    auto& [g, osc1, wave, k1, analog1, modOn, eOut, lOut, atk, pb1] = pc;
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
    return true;
}

bool XtAnalogCheck::pcmStop() {
    for (int n = 0; n < 2; ++n) {
        if (!c.call(0x894f1fd0, { tv[n] }, sp)) { std::fprintf(stderr, "stop: %s\n", c.error().c_str()); return false; }
        if (n == 0 && pc.analog1) to[0].release();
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
