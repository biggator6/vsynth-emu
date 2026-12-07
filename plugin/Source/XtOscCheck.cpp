// xt_osc <rom.2.bin> : the firmware's VariPhrase converter (0x894e2f20) run
// in the SH-4 interpreter beside the port, over knob + matrix sums −100…+100,
// the three Time Offsets, Time and Formant KF and every key; and the
// firmware's exp2 (0x894ec090) on a grid.  The matrix fetch (0x894d96d0)
// is hooked to return the case's modulation; the controller getters return
// a zeroed block, as with no controller assigned.  Run it without XT_ROUND:
// this interpreter rounds toward zero, as the SH-4 does.
// The check's parts and what they share: XtOscCheck.h (out of XtOsc.cpp in v673).  Here: main, the hooks, and
// the converters' parts.
#ifdef XT_OSC_MAIN
#include "XtOscCheck.h"
#include "XtOsc.h"
#include "XtEnvelope.h"
#include "XtFirmware.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtoscrig;

void XtOscCheck::hooks() {
    // one-off: the check's own hooks, as main had them: each check hooks the routines its own cases reach
    c.mapRam(ram, 0x100000);
    c.hook(0x894d96d0, [&](Sh4& m) { m.ret((uint32_t)mtx); });
    for (uint32_t a : { 0x894e7010u, 0x894e70b0u, 0x894e7320u, 0x894e7520u }) c.hook(a, [&](Sh4& m) { m.ret(zero); });
}

int XtOscCheck::fwPowf() {
    {   // the firmware's powf at 2 (0x8952ff9c), over the exponents the Pitch knob gets with the Matrix
        uint32_t x = 1;
        long n = 0, d = 0;
        const float two = 2.0f;
        for (int i = 0; i < 200000; ++i) {
            x = x * 1664525u + 1013904223u;
            const float y = (float)(int32_t)x * 0x1p-31f * (i % 3 == 0 ? 7.0f : i % 3 == 1 ? 1.0f : 0.01f);
            std::memcpy(&c.fb[0][4], &two, 4);
            std::memcpy(&c.fb[0][5], &y, 4);
            if (!c.call(0x8952ff9c, {}, sp)) { std::fprintf(stderr, "powf: %s\n", c.error().c_str()); return 1; }
            float fw;
            std::memcpy(&fw, &c.fb[0][0], 4);
            ++n;
            d += !bitsEq(fw, xtOscPow2(y));
        }
        std::printf("powf(2, y): %ld cases, %ld different\n", n, d);
    }
    return 0;   // as it was: not in the exit code
}

int XtOscCheck::variPhrase() {
    long cases = 0, bad = 0;
    float lo[6], hi[6];
    for (int i = 0; i < 6; ++i) lo[i] = hi[i] = 0.0f;
    const int kfs[] = { -200, -150, -100, -30, 0, 10, 50, 100, 170, 200 };
    for (int sum = -100; sum <= 100; ++sum) {
        const int knob = sum > 63 ? 63 : sum < -63 ? -63 : sum;
        mtx = sum - knob;
        for (int off = 0; off < 3; ++off)
            for (int kf : kfs)
                for (int key = 0; key < 128; key += (kf == 0 ? 1 : 3)) {
                    std::vector<uint8_t> z(0x400, 0);
                    c.write(P, z.data(), z.size()); c.write(out, z.data(), 0x100); c.write(part, z.data(), 0x200);
                    c.wr8(P + 3, (uint8_t)key); c.wr8(P + 4, 100);
                    for (uint32_t o : { 0x48u, 0x4cu, 0x4du, 0x52u, 0x56u, 0x57u }) c.wr8(P + o, (uint8_t)(int8_t)knob);
                    c.wr16(P + 0x4a, (uint16_t)(int16_t)kf); c.wr16(P + 0x54, (uint16_t)(int16_t)kf);
                    c.wr8(P + 0x61, (uint8_t)off);
                    c.wr8(P + 0x87, 6);                                  // no encode-type tail
                    c.wr32(P + 0xdc, part);
                    if (!c.call(0x894e2f20, { P, out }, sp)) { std::fprintf(stderr, "convert: %s\n", c.error().c_str()); return 1; }
                    const float fw[6] = { f32(out + 0x10), f32(out + 0x14), f32(out + 0x24), f32(out + 0x2c), f32(out + 0x3c), f32(out + 0x44) };
                    const float po[6] = { xtOscTime(sum, off, kf, key), xtOscFormant(sum, kf, key), xtOscTimeEnvDepth(sum),
                                          xtOscFormantEnvDepth(sum), xtOscTimeLfoDepth(sum), xtOscFormantLfoDepth(sum) };
                    static const char* name[6] = { "time", "formant", "time env depth", "formant env depth", "time LFO depth", "formant LFO depth" };
                    ++cases;
                    for (int i = 0; i < 6; ++i) { lo[i] = std::fmin(lo[i], fw[i]); hi[i] = std::fmax(hi[i], fw[i]); }
                    for (int i = 0; i < 6; ++i)
                        if (!bitsEq(fw[i], po[i]) && bad++ < 12)
                            std::printf("  %s: sum %d offset %d kf %d key %d: fw %.9g port %.9g\n", name[i], sum, off, kf, key, fw[i], po[i]);
                }
    }
    std::printf("converter: %ld cases × 6 values, %ld different\n", cases, bad);
    std::printf("  firmware ranges: time %g…%g, formant %g…%g, time env depth %g…%g, formant env depth %g…%g,\n"
                "  time LFO depth %g…%g, formant LFO depth %g…%g\n", lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], lo[3], hi[3],
                lo[4], hi[4], lo[5], hi[5]);
    std::printf("  e.g. FWD at key 60: Time −20 → %g, +20 → %g, +63 → %g; Formant +21 → %g octave\n",
                xtOscTime(-20, 2, 0, 60), xtOscTime(20, 2, 0, 60), xtOscTime(63, 2, 0, 60), xtOscFormant(21, 0, 60));
    return counted(bad);
}

int XtOscCheck::fwExp2() {
    long eb = 0, en = 0;
    for (int i = -60000; i <= 60000; i += 7) {
        const float x = (float)i / 10007.0f;
        uint32_t xb; std::memcpy(&xb, &x, 4); c.fb[0][4] = xb;
        if (!c.call(0x894ec090, {}, sp)) { std::fprintf(stderr, "exp2: %s\n", c.error().c_str()); return 1; }
        float fw; std::memcpy(&fw, &c.fb[0][0], 4);
        ++en;
        if (!bitsEq(fw, xtOscExp2(x)) && eb++ < 5) std::printf("  exp2(%.9g): fw %.9g port %.9g\n", x, fw, xtOscExp2(x));
    }
    std::printf("exp2: %ld arguments, %ld different\n", en, eb);
    return counted(eb);
}

int XtOscCheck::velocity() {
    // Velocity: the curve function (0x894ebd60) over every velocity, sens
    // −210…+210 and curve 0…8; the patch converters 0x894ebe20 / 0x894ebed0.
    long vb = 0, vn = 0;
    for (int curve = 0; curve <= 8; ++curve)
        for (int sens = -210; sens <= 210; ++sens)
            for (int vel = 0; vel < 128; ++vel) {
                uint32_t r0 = 0;
                if (!c.call(0x894ebd60, { (uint32_t)vel, (uint32_t)sens, (uint32_t)curve }, sp, &r0)) { std::fprintf(stderr, "vel: %s\n", c.error().c_str()); return 1; }
                ++vn;
                if ((int)(r0 & 0xffff) != xtVelCurveValue(vel, sens, curve) && vb++ < 5)
                    std::printf("  velocity %d sens %d curve %d: fw %u port %d\n", vel, sens, curve, r0 & 0xffff, xtVelCurveValue(vel, sens, curve));
            }
    for (int s = -100; s <= 100; ++s) {
        uint32_t r0 = 0;
        c.call(0x894ebe20, { (uint32_t)s }, sp, &r0);
        ++vn;
        if ((int16_t)r0 != xtVelSens(s) && vb++ < 10) std::printf("  sens %d: fw %d port %d\n", s, (int16_t)r0, xtVelSens(s));
    }
    for (int k = -3; k <= 12; ++k) {
        uint32_t r0 = 0;
        c.call(0x894ebed0, { (uint32_t)k }, sp, &r0);
        ++vn;
        if ((int)r0 != xtVelCurve(k) && vb++ < 15) std::printf("  curve %d: fw %d port %d\n", k, (int)r0, xtVelCurve(k));
    }
    std::printf("velocity: %ld cases, %ld different\n", vn, vb);
    return counted(vb);
}

int XtOscCheck::levels() {
    // The level slots of the converter (+0x54 level, +0x58 LFO depth, +0x5c gain)
    long lb = 0, ln = 0;
    mtx = 0;
    const int lkfs[] = { -200, -110, -30, 0, 50, 200 };
    const int sens[][2] = { { 0, 1 }, { 32, 1 }, { 63, 2 }, { -40, 3 }, { 7, 4 }, { 33, 5 }, { -63, 6 }, { 50, 7 }, { 20, 0 } };
    for (int level = 0; level < 128; ++level)
        for (int kf : lkfs)
            for (int key = 0; key < 128; key += 5)
                for (const auto& sv : sens) {
                    std::vector<uint8_t> z(0x400, 0);
                    c.write(P, z.data(), z.size()); c.write(out, z.data(), 0x100); c.write(part, z.data(), 0x200);
                    const int vel = (level * 7 + key) & 127, gainDb = (level % 25) - 12, lfo = ((level * 3 + kf) % 200 + 200) % 200 - 100;
                    c.wr8(P + 3, (uint8_t)key); c.wr8(P + 4, (uint8_t)vel);
                    c.wr8(P + 0xa, (uint8_t)(int8_t)gainDb);
                    c.wr8(P + 0x1c, (uint8_t)level); c.wr16(P + 0x1e, (uint16_t)(int16_t)kf); c.wr8(P + 0x20, (uint8_t)(int8_t)lfo);
                    c.wr8(P + 0x21, (uint8_t)xtVelCurve(sv[1])); c.wr16(P + 0x22, (uint16_t)(int16_t)xtVelSens(sv[0]));
                    c.wr8(P + 0x84, 127); c.wr8(P + 0x86, 127);
                    c.wr8(P + 0x61, 2); c.wr8(P + 0x87, 6);
                    c.wr32(P + 0xdc, part);
                    if (!c.call(0x894e2f20, { P, out }, sp)) { std::fprintf(stderr, "convert: %s\n", c.error().c_str()); return 1; }
                    const float fw[3] = { f32(out + 0x54), f32(out + 0x58), f32(out + 0x5c) };
                    const float po[3] = { xtOscLevel(level, kf, key, xtVelGain(vel, sv[0], sv[1])), xtOscLevelLfoDepth(lfo), xtOscGain(gainDb) };
                    static const char* name[3] = { "level", "level LFO depth", "gain" };
                    ++ln;
                    for (int i = 0; i < 3; ++i)
                        if (!bitsEq(fw[i], po[i]) && lb++ < 8)
                            std::printf("  %s: level %d kf %d key %d vel %d sens %d curve %d gain %d: fw %.9g port %.9g\n", name[i], level, kf, key, vel,
                                        sv[0], sv[1], gainDb, fw[i], po[i]);
                }
    std::printf("level slots: %ld cases × 3 values, %ld different\n", ln, lb);
    return counted(lb);
}

int XtOscCheck::gainTarget() {
    // The gain target (0x894f3dc0) and its note-on form (0x894f3e20) on a
    // voice whose OSC amp envelope and LFO are given objects.
    long gb = 0, gn = 0;
    const float envs[] = { 0.0f, 0.13f, 0.5f, 0.99999f, 1.0f }, lfos[] = { -1.0f, -0.37f, 0.0f, 0.62f, 1.0f };
    const float depths[] = { -1.0f, -0.25f, 0.0f, 0.3f, 1.0f }, levels[] = { 0.0f, 0.2f, 0.75f, 1.0f }, gains[] = { 0.25f, 1.0f, 4.0f };
    for (float e : envs) for (float l : lfos) for (float d : depths) for (float lv : levels) for (float g : gains) for (int atk = 0; atk < 2; ++atk) {
        std::vector<uint8_t> z(0x1000, 0);
        c.write(V, z.data(), z.size());
        c.write(ENV, z.data(), 0x100); c.write(LFO, z.data(), 0x100);
        c.wr32(V + 0x97c, ENV); c.wr32(V + 0x98c, LFO);
        wf(ENV + 0x4c, e); wf(ENV + 0x1c, atk ? 25.0f : 0.0f); wf(ENV + 0x2c, 0.0f);
        wf(LFO + 0x38, l);
        wf(V + 0x54, lv); wf(V + 0x58, d); wf(V + 0x5c, g);
        for (int on = 0; on < 2; ++on) {
            if (!c.call(on ? 0x894f3e20 : 0x894f3dc0, { V }, sp)) { std::fprintf(stderr, "gain: %s\n", c.error().c_str()); return 1; }
            float fw; std::memcpy(&fw, &c.fb[0][0], 4);
            const float po = xtOscGainTarget(g, lv, on && atk ? 0.0f : e, l, d);
            ++gn;
            if (!bitsEq(fw, po) && gb++ < 5) std::printf("  gain target%s: env %g lfo %g depth %g level %g gain %g: fw %.9g port %.9g\n",
                                                          on ? " (note-on)" : "", e, l, d, lv, g, fw, po);
        }
    }
    std::printf("gain target: %ld cases, %ld different\n", gn, gb);
    return counted(gb);
}

int main(int argc, char** argv) {
    if (argc < 2 || !xtOscLoadTables(argv[1]) || !xtEnvLoadTables(argv[1]) || !xtFwOpen(argv[1])) { std::fprintf(stderr, "usage: xt_osc rom.2.bin\n"); return 2; }
    std::vector<float> ks;
    if (!xtFwOscTimeKeyScales(ks)) { std::fprintf(stderr, "time key scales failed\n"); return 1; }
    xtOscSetTimeKeyScales(ks.data());
    if (!xtFwOscWaveGains(ks)) { std::fprintf(stderr, "wave gains failed\n"); return 1; }
    xtOscSetWaveGains(ks.data());
    {   // the Pitch ratios: std::pow before the firmware's powf is loaded
        std::vector<float> pr;
        if (!xtFwOscPitchRatios(pr)) { std::fprintf(stderr, "pitch ratios failed\n"); return 1; }
        int d = 0;
        for (int p = -63; p <= 63; ++p) d += xtPitchRatio(p) != pr[(size_t)(p + 63)];
        xtOscSetPitchRatios(pr.data());
        std::printf("pitch ratios: xtOscPow2 differs from the firmware's powf on %d of 127\n", d);
    }
    XtOscCheck check;
    if (!check.c.loadRom(argv[1])) return 1;
    check.hooks();
    for (const auto run : kXtOscParts) {
        if (const int failed = (check.*run)()) return failed;
    }
    return check.different ? 3 : 0;
}
#endif
