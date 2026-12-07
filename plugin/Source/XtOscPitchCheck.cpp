// xt_osc's check of the pitch path (XtOscCheck.h; out of XtOsc.cpp in v673): pitch10, the converter's pitch slots
// and the pitch target; then, after the portamento's parts, a note's tuning and the bend.
#ifdef XT_OSC_MAIN
#include "XtOscCheck.h"
#include "XtOsc.h"
#include "XtEnvelope.h"
#include "XtKeys.h"
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtoscrig;

int XtOscCheck::pitch10() {
    // Pitch.  0x894e1250 (its fifth argument, the centre key, on the stack)
    // over keys, Coarse, Pitch KF and Fine.
    long pb = 0, pn = 0;
    const int pkfs[] = { -2000, -1500, -1000, -990, -10, 0, 10, 500, 990, 1000, 1010, 2000 };
    for (int key = 0; key < 128; ++key)
        for (int coarse = -60; coarse <= 60; coarse += 4)
            for (int kf : pkfs)
                for (int fine : { -500, -37, 0, 1, 499 }) {
                    c.wr32(sp, 60);
                    uint32_t r0 = 0;
                    if (!c.call(0x894e1250, { (uint32_t)key, (uint32_t)(int32_t)coarse, (uint32_t)(int32_t)kf, (uint32_t)(int32_t)fine }, sp, &r0)) {
                        std::fprintf(stderr, "pitch10: %s\n", c.error().c_str()); return 1;
                    }
                    ++pn;
                    if ((int32_t)r0 != xtPitch10(key, coarse, kf, fine) && pb++ < 5)
                        std::printf("  pitch10 key %d coarse %d kf %d fine %d: fw %d port %d\n", key, coarse, kf, fine, (int32_t)r0, xtPitch10(key, coarse, kf, fine));
                }
    std::printf("pitch10: %ld cases, %ld different\n", pn, pb);
    return counted(pb);
}

int XtOscCheck::pitchSlots() {
    // The converter's pitch slots with the SOLO tail (+0x87 = 1, playback
    // mode RETRIGGER): +8 and +0x68 (the cents at the key and at +0x7c's key),
    // +0xc (the Pitch ratio), +0x1c and +0x34 (the envelope and LFO depths),
    // over knob + matrix sums, keys, Coarse, KF, Fine, Original Key, the
    // wave's shift (+0x85) and Robot.
    long cb = 0, cn = 0;
    const int ckfs[] = { -2000, -730, 0, 500, 1000, 2000 };
    for (int sum = -100; sum <= 100; ++sum) {
        const int knob = sum > 63 ? 63 : sum < -63 ? -63 : sum;
        mtx = sum - knob;
        for (int kf : ckfs)
            for (int key = (sum + 100) % 9; key < 128; key += 9) {
                const int coarse = ((sum * 7 + key) % 97) - 48, fine = ((key * 13 + sum) % 1001) - 500;
                const int orig = (key * 5 + 3 * sum + 300) % 128, shift = ((sum + key) % 25) - 12, key2 = (key * 3 + 11) % 128;
                const bool robot = ((key + sum) & 3) == 1;
                std::vector<uint8_t> z(0x400, 0);
                c.write(P, z.data(), z.size()); c.write(out, z.data(), 0x100); c.write(part, z.data(), 0x200);
                c.wr8(P + 3, (uint8_t)key); c.wr8(P + 4, 100);
                for (uint32_t o : { 0x0cu, 0x10u, 0x11u }) c.wr8(P + o, (uint8_t)(int8_t)knob);
                c.wr16(P + 0xe, (uint16_t)(int16_t)kf); c.wr16(P + 0x68, (uint16_t)(int16_t)coarse); c.wr32(P + 0x70, (uint32_t)(int32_t)fine);
                c.wr8(P + 0x7c, (uint8_t)key2); c.wr8(P + 0x85, (uint8_t)(int8_t)shift); c.wr8(P + 0x88, (uint8_t)orig);
                c.wr8(P + 0x5d, robot ? 1 : 0); c.wr8(P + 0x60, robot ? 1 : 0);
                c.wr8(P + 0x61, 2); c.wr8(P + 0x87, 1);
                c.wr32(P + 0xdc, part);
                if (!c.call(0x894e2f20, { P, out }, sp)) { std::fprintf(stderr, "convert: %s\n", c.error().c_str()); return 1; }
                const float fw[5] = { f32(out + 8), f32(out + 0x68), f32(out + 0xc), f32(out + 0x1c), f32(out + 0x34) };
                const float dc = xtPitchDepthCents((float)knob);
                const float po[5] = { xtPitchCents(key, coarse, kf, fine, orig - shift, robot), xtPitchCents(key2, coarse, kf, fine, orig - shift, robot),
                                      xtPitchRatio(sum), dc, dc };
                static const char* name[5] = { "cents", "cents (+0x7c)", "pitch ratio", "env depth", "LFO depth" };
                ++cn;
                for (int i = 0; i < 5; ++i)
                    if (!bitsEq(fw[i], po[i]) && cb++ < 10)
                        std::printf("  %s: sum %d kf %d key %d coarse %d fine %d orig %d shift %d robot %d: fw %.9g port %.9g\n", name[i], sum, kf, key,
                                    coarse, fine, orig, shift, (int)robot, fw[i], po[i]);
                if (((c.rd8(out + 0xb4) & 0x10) != 0) != robot && cb++ < 10) std::printf("  robot flag: key %d sum %d\n", key, sum);
            }
    }
    std::printf("pitch slots: %ld cases × 5 values, %ld different\n", cn, cb);
    return counted(cb);
}

int XtOscCheck::pitchTarget() {
    // The pitch target (0x894f3a00 note-on, 0x894f3ba0 update) on a voice
    // with given envelope and LFO objects, the portamento ramp (+0x880)
    // inactive or running, and the wave's +0x990/+0x994/+0x998; and the voice
    // update's 70% step (0x8950c1b0, its pitch slot +0x144).
    const uint32_t RAMP = V + 0x880;
    long tb = 0, tn = 0, sb = 0, sn = 0;
    const float tcents[] = { -9000.0f, -6000.0f, -1234.5f, -100.0f, -0.3f, 0.0f, 0.1f, 37.0f, 700.0f, 1200.0f, 5999.9f, 6000.0f, 7000.0f };
    const float tenv[] = { 0.0f, 0.25f, 1.0f }, tedep[] = { -6000.0f, -100.0f, 0.0f, 40.0f, 1200.0f };
    const float tlfo[] = { -1.0f, -0.4f, 0.0f, 0.7f, 1.0f }, tldep[] = { -1200.0f, 0.0f, 13.0f, 6000.0f };
    const float tratio[] = { 0.03125f, 0.5f, 1.0f, 1.0594631f, 32.0f };
    for (float ce : tcents) for (float e : tenv) for (float ed : tedep) for (float l : tlfo) for (float ld : tldep) for (float ra : tratio)
        for (int variant = 0; variant < 3; ++variant) {
            std::vector<uint8_t> z(0x1000, 0);
            c.write(V, z.data(), z.size());
            c.write(ENV, z.data(), 0x100); c.write(LFO, z.data(), 0x100);
            for (uint32_t o = 0; o < 16; o += 4) { c.wr32(V + 0x970 + o, ENV); c.wr32(V + 0x980 + o, LFO); }
            wf(ENV + 0x4c, e); wf(LFO + 0x38, l);
            wf(V + 8, ce); wf(V + 0xc, ra); wf(V + 0x1c, ed); wf(V + 0x34, ld);
            float ramp = 0.0f, rate = 1.0f, offset = 0.0f, detune = 0.0f;
            if (variant == 1) { ramp = -250.0f; c.wr32(RAMP + 4, 1); wf(RAMP + 0x3c, ramp); }
            if (variant == 2) { rate = 44000.0f / 44100.0f; offset = 12.5f; detune = -7.25f; }
            wf(V + 0x990, rate); wf(V + 0x994, offset); wf(V + 0x998, detune);
            const float po = xtPitchTarget(ce, e, ed, l, ld, ra, ramp, offset, rate, detune);
            for (int on = 0; on < 2; ++on) {
                if (!c.call(on ? 0x894f3a00 : 0x894f3ba0, { V }, sp)) { std::fprintf(stderr, "pitch target: %s\n", c.error().c_str()); return 1; }
                float fw; std::memcpy(&fw, &c.fb[0][0], 4);
                ++tn;
                if (!bitsEq(fw, po) && tb++ < 8)
                    std::printf("  pitch target%s: cents %g env %g×%g lfo %g×%g ratio %g variant %d: fw %.9g port %.9g\n", on ? " (note-on)" : "",
                                ce, e, ed, l, ld, ra, variant, fw, po);
            }
            if (variant == 0 && e != 1.0f) {
                const float cur = 0.37f * ra + 0.001f * ce;
                wf(V + 0x144, cur);
                if (!c.call(0x8950c1b0, { V }, sp)) { std::fprintf(stderr, "voice update: %s\n", c.error().c_str()); return 1; }
                ++sn;
                if (!bitsEq(f32(V + 0x144), xtOscSmooth(cur, po)) && sb++ < 5)
                    std::printf("  70%% step from %.9g to %.9g: fw %.9g port %.9g\n", cur, po, f32(V + 0x144), xtOscSmooth(cur, po));
            }
        }
    std::printf("pitch target: %ld cases, %ld different; voice update step: %ld cases, %ld different\n", tn, tb, sn, sb);
    return counted(tb + sb);
}

int XtOscCheck::tuning() {
    // The note's tuning: the random generator's power-on seed (0x894e5010),
    // then the per-note OSC setup (0x894e4c30; the converter it calls,
    // 0x894e48a0, returns at once) over random parts, keys, patch Coarse/
    // Fine/Scale Tune, OSC Coarse/Fine, Random Pitch Depth and bend, the
    // generator running on from case to case; and the bend (0x894e9fe0) on
    // every bender value and range.
    c.hook(0x894e48a0, [](Sh4& m) { m.ret(0); });
    mtx = 0;
    constexpr uint32_t kPartBase = 0x89d1b070, kSeed = 0x89d1b068;
    if (!c.call(0x894e5010, {}, sp)) { std::fprintf(stderr, "random seed: %s\n", c.error().c_str()); return 1; }
    long nb = 0, nn = 0;
    if (c.rd16(kSeed) != 0x7ab7) { std::printf("  power-on seed: fw %04x\n", c.rd16(kSeed)); ++nb; }
    const uint32_t NP = ram + 0x30000, NQ = ram + 0x30200, NN = ram + 0x30300, NB = ram + 0x30400, NR = ram + 0x30500, NO = ram + 0x30600;
    XtPitchRandom gen;
    for (int k = 0; k < 300000; ++k) {
        const int part = (int)(rnd() % 16), key = (int)(rnd() % 128), prev = (int)(rnd() % 128);
        XtTuning t;
        t.coarse = (int)(rnd() % 97) - 48; t.fine = (int)(rnd() % 101) - 50;
        t.scaleOn = rnd() % 3 != 0;
        for (int& s : t.scale) s = (int)(rnd() % 128) - 64;
        const int oc = (int)(rnd() % 97) - 48, of = (int)(rnd() % 101) - 50, ri = rnd() % 4 == 0 ? 0 : (int)(rnd() % 31);
        const int bend = rnd() % 3 == 0 ? 0 : xtPitchBend((int)(rnd() % 16384), (int)(rnd() % 49), (int)(rnd() % 49));
        const uint32_t hdr = kPartBase + (uint32_t)part * 0xc20;
        std::vector<uint8_t> z(0x100, 0);
        c.write(hdr, z.data(), 0x20); c.write(NP, z.data(), 0x100); c.write(NO, z.data(), 0x100);
        c.wr8(hdr + 1, (uint8_t)(int8_t)t.coarse); c.wr16(hdr + 2, (uint16_t)(int16_t)(t.fine * 10));
        for (int i = 0; i < 12; ++i) c.wr16(hdr + 6 + 2 * (uint32_t)i, (uint16_t)(int16_t)(t.scaleOn ? t.scale[i] * 10 : 0));
        c.wr32(NQ, NN); c.wr8(NN + 0xd, (uint8_t)key); c.wr8(NN + 0xf, 100); c.wr32(NN + 8, NB); c.wr8(NB, (uint8_t)part);
        c.wr32(NN + 4, NR); c.wr8(NR + 0x20, (uint8_t)prev);
        c.wr8(NP, (uint8_t)part); c.wr8(NP + 2, (uint8_t)(k & 1));
        c.wr8(NP + 0x16, (uint8_t)(int8_t)oc); c.wr16(NP + 0x18, (uint16_t)(int16_t)(of * 10));
        c.wr16(NP + 0x1a, (uint16_t)xtRandomPitchDepth(ri));
        c.wr32(NP + 0xdc, NO); c.wr32(NO + 0x174, (uint32_t)bend);
        if (!c.call(0x894e4c30, { NP, NQ, out }, sp)) { std::fprintf(stderr, "note setup: %s\n", c.error().c_str()); return 1; }
        const int r = gen.next(xtRandomPitchDepth(ri));
        const int fc = (int16_t)c.rd16(NP + 0x68), fr = (int32_t)c.rd32(NP + 0x6c), ff = (int32_t)c.rd32(NP + 0x70);
        const int pc = xtNoteCoarse(t, oc), pf = xtNoteFine(t, key, of, bend, r);
        ++nn;
        if ((fc != pc || fr != r || ff != pf || (int16_t)c.rd16(kSeed) != gen.state()) && nb++ < 6)
            std::printf("  note setup part %d key %d: fw coarse %d random %d fine %d seed %d, port %d %d %d %d\n", part, key, fc, fr, ff,
                        (int16_t)c.rd16(kSeed), pc, r, pf, gen.state());
    }
    std::printf("note tuning: %ld cases, %ld different\n", nn, nb);
    return counted(nb);
}

int XtOscCheck::bend() {
    long bb = 0, bn = 0;
    const uint32_t BO = ram + 0x31000, BC = ram + 0x31400;
    for (int up = 0; up <= 48; ++up)
        for (int b = 0; b < 16384; ++b) {
            const int down = 48 - up;
            std::vector<uint8_t> z(0x200, 0);
            c.write(BO, z.data(), 0x184); c.write(BC, z.data(), 0x100);
            c.wr32(BO + 0x168, BC); c.wr16(BC, (uint16_t)b);
            c.wr16(BO + 0x170, (uint16_t)(up * 1000)); c.wr16(BO + 0x172, (uint16_t)(down * 1000));
            if (!c.call(0x894e9fe0, { BO }, sp)) { std::fprintf(stderr, "bend: %s\n", c.error().c_str()); return 1; }
            ++bn;
            if ((int32_t)c.rd32(BO + 0x174) != xtPitchBend(b, up, down) && bb++ < 5)
                std::printf("  bend %d up %d down %d: fw %d port %d\n", b, up, down, (int32_t)c.rd32(BO + 0x174), xtPitchBend(b, up, down));
        }
    std::printf("pitch bend: %ld cases, %ld different (full up at 2: %d, full down: %d)\n", bn, bb, xtPitchBend(16383, 2, 2), xtPitchBend(0, 2, 2));
    return counted(bb);
}
#endif
