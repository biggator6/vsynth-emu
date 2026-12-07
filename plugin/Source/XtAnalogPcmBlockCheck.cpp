// xt_analog's check (XtAnalogCheck.h): the PCM tone case's blocks (v680, out of XtAnalogPcmCaseCheck.cpp): every
// fifth an update of both voices, then the tone's render against the port's OSCs and the MOD's or the plain mix.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>

using namespace xtf;

bool XtAnalogCheck::pcmBlocks() {
    const int nBlocks = pc.g % 16 == 9 ? 420 : 30;   // some reach the end of the wave
    for (int blk = 0; blk < nBlocks; ++blk) {
        if (blk % 5 == 4 && !pcmUpdate(blk)) return false;
        const int r = pcmBlock(blk);
        if (r < 0) return false;
        if (r > 0) break;
    }
    return true;
}

bool XtAnalogCheck::pcmUpdate(int blk) {
    auto& [g, osc1, wave, k1, analog1, modOn, eOut, lOut, atk, pb1] = pc;
    pcmDraw();
    for (int n = 0; n < 2; ++n) {
        if (wave[n] && blk % 10 == 9) {      // a new Energy, as a new block leaves it at +0x18
            pv[n].k.energy = (int)(rnd() % 128);
            wf(tv[n] + 0x18, xtOscEnergy(pv[n].k.energy));
        }
        if (!c.call(0x894f2090, { tv[n], 1 }, sp)) { std::fprintf(stderr, "update: %s\n", c.error().c_str()); return false; }
        if (wave[n]) {
            PcmVoice& s = pv[n];
            const PcmTargets t = pcmTargets(n, false);
            s.curA = xtOscSmooth(s.curA, t.ratio);
            s.curF = xtOscSmooth(s.curF, t.formant);
            s.curG = xtOscSmooth(s.curG, t.energy);
            s.curWalk = xtOscSmooth(s.curWalk, t.walk);
            s.curGain = xtOscSmooth(s.curGain, t.gain);
            if (s.W->type == 1) { s.solo.setRates(s.curA, s.curF, s.curWalk); s.solo.setEnergy(s.curG); s.solo.setGain(s.curGain); }
            else { s.mb.setRates(s.curA, s.curWalk); s.mb.setGainXt(s.curGain); }
            ++pn;
            if (!pcmValuesSame(n, "update", blk)) ++pd;
        } else if (n == 0 && analog1) {
            const float ratio = xtPitchTarget(f32(V1 + 8), eOut[1], f32(V1 + 0x1c), lOut[1], f32(V1 + 0x34), f32(V1 + 0xc));
            const float gt = xtOscGainTarget(f32(V1 + 0x5c), f32(V1 + 0x54), eOut[4], lOut[1], f32(V1 + 0x58));
            to[0].update(pb1, ratio, gt, eOut[3], eOut[2], lOut[1]);
            ++pn;
            if (!fieldsSame(0) && pd++ < 12) std::printf("  pcm %d.%d analog update\n", g, blk);
        }
    }
    return true;
}

int XtAnalogCheck::pcmBlock(int blk) {
    auto& [g, osc1, wave, k1, analog1, modOn, eOut, lOut, atk, pb1] = pc;
    XtMod& pMod = toneMod;
    mask2 = 0xdeadbeef;
    if (!c.call(0x894f6d40, { TN, BUF }, sp)) {
        if (c.error().find("read") != std::string::npos) {
            ++pOut2;
            return 1;
        }
        std::fprintf(stderr, "pcm %d.%d render: %s\n", g, blk, c.error().c_str());
        return -1;
    }
    if (mask2 != 0 && pm2++ < 6) std::printf("  pcm %d.%d: OSC 2's mask %08x\n", g, blk, mask2);
    // OSC 2, then OSC 1, in the XT's units, as XtSynth's mix takes them
    float l[2][64] = {};
    // while the MOD's flag is set OSC 2's mask goes to it, as XtSynth's Osc1 step hands it: a PCM OSC's is 0 (v680)
    if (pMod.syncOn()) pMod.setMask(0);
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
    return 0;
}
#endif
