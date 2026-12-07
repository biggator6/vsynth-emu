// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): one voice's case.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

bool XtAnalogCheck::voiceCase(int g, int wi) {
    Case k = newCase(false);
    k.p.wave = waves[wi];
    if (wi >= kSub) {
        k.p.subOctave = 1 + (int)(rnd() % 3); k.p.subLevel = (int)(rnd() % 128); k.p.detune = (int)(rnd() % 127) - 63;
        if (g % 8 == 6) k.p.detune = 0;        // the second wave an exact octave, or in unison
        if (g % 8 == 7) {                      // Pulse Widths at the ends, and the highest notes: the limits past ½
            k.p.pw = rnd() & 1 ? 63 : -63; k.p.pwKf = k.p.pwEnv = k.p.pwLfo = 0;
            k.key = 90 + (int)(rnd() % 38); k.coarse = (int)(rnd() % 25);
        }
    }
    if (k.p.wave >= 11) k.p.detune = (int)(rnd() % 127) - 63;
    if (k.p.wave >= 9 && k.p.wave <= 10 && g % 8 == 2) {         // the LA note-on's second wave starting exactly on 1
        k.p.impact = 0; k.p.pw = 0; k.p.pwKf = k.p.pwEnv = k.p.pwLfo = 0;
        if (wi >= kSub) { k.p.subOctave = 3; k.p.detune = 0; k.p.fatKf = k.p.fatEnv = k.p.fatLfo = 0; }   // and the second wave's, its pitch the first's
    }
    if (g % 8 == 1) {                          // SQUARE's pitch steps: G4, A4, A#4, C#5, F#5 untuned
        static const int steps[5] = { 67, 69, 70, 73, 78 };
        k.key = steps[rnd() % 5]; k.coarse = 0; k.fine = 0; k.kf = 1000;
    }
    code = xtAnalogCode(k.p.wave);
    if (code == 12 && g % 8 == 4) {            // the lowest notes: the delay halved twice
        k.key = (int)(rnd() % 6); k.coarse = -12; k.fine = 0; k.kf = 1000;
    }
    mtx = 0;
    writeInput(k);
    if (!c.call(0x894e1920, { P, V }, sp)) { std::fprintf(stderr, "converter: %s\n", c.error().c_str()); return false; }
    wf(V + 0x990, 1.0f); wf(V + 0x994, 0.0f);
    const XtAnalogBlock b = portBlock(k);
    // the envelopes' and the LFO's outputs; the amp envelope's attack time for the note-on gain
    float eP = frnd(-1, 1), eF = frnd(0, 1), eW = frnd(0, 1), eA = frnd(0, 1), lfo = frnd(-1, 1);
    if (rnd() % 4 == 0) eF = eW = 0;
    const bool atk = rnd() & 1;
    wf(EP + 0x4c, eP); wf(EF + 0x4c, eF); wf(EW + 0x4c, eW); wf(EA + 0x4c, eA); wf(LF + 0x38, lfo);
    wf(EA + 0x1c, atk ? 25.0f : 0.0f); wf(EA + 0x2c, 0.0f);
    auto ratioOf = [&]() { return xtPitchTarget(f32(V + 8), eP, f32(V + 0x1c), lfo, f32(V + 0x34), f32(V + 0xc)); };
    auto gainOf = [&](bool on) { return xtOscGainTarget(f32(V + 0x5c), f32(V + 0x54), on && atk ? 0.0f : eA, lfo, f32(V + 0x58)); };
    if (code == 12 && g % 8 == 3) {            // other lines in use, sometimes all of them
        const bool all = g % 16 == 3;
        for (int i = 0; i < XtAnalogShared::kLines; ++i) {
            const uint8_t u = all ? 1 : (uint8_t)(rnd() & 1);
            c.wr8(kFbFlags + (uint32_t)i, u); shared.lineUsed[i] = u;
        }
    }
    if (code == 11 && g % 16 == 5) {           // the shared counter's step landing exactly on 1
        float x = sub(1.0f, K(0x3dcccccd));
        while (1.0f > add(x, K(0x3dcccccd))) x = std::nextafter(x, 2.0f);
        wf(kSsCount, x); shared.superSaw = x;
    }
    if (!c.call(0x89504af0, { V }, sp)) { std::fprintf(stderr, "note-on: %s\n", c.error().c_str()); return false; }
    osc.noteOn(b, ratioOf(), gainOf(false), gainOf(true), eF, eW, lfo, shared);
    ++nn;
    if (!stateSame(true) && nb++ < 6) dump("note-on", g, 0);
    if (!c.call(0x89505170, { V }, sp)) { std::fprintf(stderr, "install: %s\n", c.error().c_str()); return false; }
    const uint32_t fn = c.rd32(V + 0x968), want = wi >= kSub ? subRoutine[code] : routine[code];
    if (fn != want && wb++ < 4) std::printf("  install code %d: routine %08x, the map has %08x\n", code, fn, want);
    if (code == 12 && !linesSame() && nb++ < 6) dump("lines at note-on", g, 0);
    const int nBlk = code == 12 && g % 8 == 0 ? 120 : 40;     // FEEDBACK-OSC's line wraps after 85
    for (int blk = 0; blk < nBlk; ++blk) {
        if (blk % 5 == 4) {
            eP = frnd(-1, 1); eF = frnd(0, 1); eW = frnd(0, 1); eA = frnd(0, 1); lfo = frnd(-1, 1);
            wf(EP + 0x4c, eP); wf(EF + 0x4c, eF); wf(EW + 0x4c, eW); wf(EA + 0x4c, eA); wf(LF + 0x38, lfo);
            if (!c.call(0x89505400, { V }, sp)) { std::fprintf(stderr, "update: %s\n", c.error().c_str()); return false; }
            osc.update(b, ratioOf(), gainOf(false), eF, eW, lfo);
            ++nn;
            if (!stateSame(false) && nb++ < 6) dump("update", g, blk);
        }
        if (blk % 6 == 2) {                    // the phase exactly on a breakpoint (as the routine forms it), or 0
            float pts[9];
            const int n = osc.breakpoints(pts);
            pts[n] = 0.0f;
            const float p = pts[rnd() % (uint32_t)(n + 1)];
            if (wi < kSub && (code <= 1 || (code != 8 && p >= 0.0f && 1.0f > p))) { wf(V + 0x1d4, p); osc.setPhase(p); }   // HQ: its own units
            if (wi >= kSub && code <= 1) { wf(V + 0x1d4, p); osc.setPhase(p); }
        }
        if (osc.subActive() && code != 0 && code != 1 && code != 8 && blk % 6 == 2) {   // each phase on a turn of its wave, or a step from 1
            auto place = [&](float w, float inc, float end) {
                float x = w;
                switch (rnd() % 5) {
                case 0: x = 0.0f; break;
                case 1: x = w; break;
                case 2: x = sub(1.0f, inc); while (1.0f > add(x, inc)) x = std::nextafter(x, 2.0f); break;
                case 3: x = code == 5 ? sub(1.0f, end) : mul(w, kHalf); break;
                default:                                // JUNO's pulse turning
                    x = sub(kHalf, mul(0.25f, w));
                    while (1.0f > add(add(mul(0.25f, w), x), add(mul(0.25f, w), x))) x = std::nextafter(x, 2.0f);
                    break;
                }
                return 0.0f > x || !(1.0f > x) ? 0.0f : x;
            };
            const float pm = place(osc.pw(), osc.laStep(), osc.rampEnd()), ps = place(osc.subPw(), osc.subStep(), osc.rampEnd2());
            wf(V + 0x1d4, pm); osc.setPhase(pm);
            wf(V + 0x1fc, ps); osc.setSubPhase(ps);
            if (code == 7 && rnd() % 4 == 0) { wf(V + 0x1cc, -0.25f); osc.setPw(-0.25f); }   // JUNO's x below 0, which no note here reaches
        }
        if (osc.subActive() && code == 10 && blk % 6 == 3) {   // LA-SAW's second waves landing on −1 after their two subtractions, or at their turns
            auto landing = [&](float inc) {
                const float zs[3] = { add(add(-1.0f, inc), inc), 0.0f, 1.0f };
                float z = zs[rnd() % 3];
                if (z != 0.0f && z != 1.0f) while (sub(sub(z, inc), inc) > -1.0f) z = std::nextafter(z, -2.0f);
                return z;
            };
            const float z2 = landing(osc.laStep()), z3 = landing(osc.subStep());
            wf(V + 0x218, z2); osc.setLaPhase2(z2);
            wf(V + 0x21c, z3); osc.setLaPhase3(z3);
        }
        if (!osc.subActive() && code == 10 && blk % 6 == 3) {      // LA-SAW's z landing on −1 after its four subtractions, or at its turns
            const float s = osc.laStep();
            const float zs[3] = { add(add(add(add(-1.0f, s), s), s), s), 0.0f, 1.0f };
            const float z = zs[rnd() % 3];
            wf(V + 0x218, z); osc.setLaPhase2(z);
        }
        if (code == 12 && blk % 8 == 7 && !linesSame() && db[wi]++ < 4) dump("lines", g, blk);
        if (code == 12 && g % 8 == 0 && blk == 90) {  // the line full: a period exactly at the delay's limit, or past twice it
            float r = 0.0167f;
            if (g % 16 == 0) {
                r = div(div(1.0f, 2699.0f), K(0x3c2377ed));
                while (div(1.0f, mul(r, K(0x3c2377ed))) > 2699.0f) r = std::nextafter(r, 2.0f);
                while (2699.0f > div(1.0f, mul(r, K(0x3c2377ed)))) r = std::nextafter(r, 0.0f);
            }
            wf(V + 0x144, r); osc.setRatio(r);
        }
        if (code == 11 && blk % 6 == 3) {      // the side saws landing on 1, or at the Slope's turn
            const bool turn = rnd() & 1;
            for (int i = 0; i < 6; ++i) {
                const float st = mul(osc.ratio(), K(0x3c2377ed)), d = mul(osc.detune(), st);
                const float inc[6] = { add(st, d), sub(st, d), add(st, mul(d, K(0x404ccccd))), sub(st, mul(d, K(0x404ccccd))), add(st, mul(d, K(0x40b33333))), sub(st, mul(d, K(0x40b33333))) };
                const float p = turn ? osc.pwTarget() : sub(1.0f, inc[i]);
                wf(V + 0x25c + 4 * (uint32_t)i, p); osc.setSidePhase(i, p);
            }
        }
        const uint32_t sync = rnd() % 8 == 0 ? ((uint32_t)rnd() << 16 | rnd()) & ((uint32_t)rnd() << 16 | rnd()) : 0u;
        uint32_t mask = 0;
        if (!c.call(fn, { BUF, V + 0xd4, sync }, sp, &mask)) { std::fprintf(stderr, "%s: %s\n", waveName[wi], c.error().c_str()); return false; }
        float lr[64];
        const uint32_t pm = osc.process(lr, sync);
        ++dn[wi];
        for (int i = 0; i < 64; i += 2) peak[wi] = std::fmax(peak[wi], std::fabs(lr[i]));
        bool ok = stateSame(true);
        for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
        if (mask != pm && mb++ < 4) std::printf("  %s %d block %d: mask %08x, port %08x\n", waveName[wi], g, blk, mask, pm);
        if (!ok && db[wi]++ < 4) {
            int i = 0;
            while (i < 64 && same(f32(BUF + 4 * (uint32_t)i), lr[i])) ++i;
            std::printf("  %s %d block %d: first difference at %d: fw %.9g port %.9g\n", waveName[wi], g, blk, i,
                        i < 64 ? f32(BUF + 4 * (uint32_t)i) : 0.0f, i < 64 ? lr[i] : 0.0f);
            dump(waveName[wi], g, blk);
        }
    }
    if (code == 12) {                          // the voice's stop frees the line
        if (!linesSame() && nb++ < 6) dump("lines at the end", g, 0);
        if (!c.call(0x895053c0, { V }, sp)) { std::fprintf(stderr, "reset: %s\n", c.error().c_str()); return false; }
        osc.release();
        if (!linesSame() && nb++ < 6) dump("reset", g, 0);
    }
    if (allFields) {
        if (code != 12) {                      // the voice's stop leaves these alone
            if (!c.call(0x895053c0, { V }, sp)) { std::fprintf(stderr, "reset: %s\n", c.error().c_str()); return false; }
            osc.release();
            if (!stateSame(true) && nb++ < 6) dump("stop", g, 0);
        }
        otherSame();
    }
    return true;
}
#endif
