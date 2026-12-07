// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): the stereo flag at the tone's note-on, and the TVA's render.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

int XtAnalogCheck::stereoFlag() {
    // The stereo flag.  A voice's +0x960 is 1 for a stereo wave.  The tone's note-on
    // (0x894f5e60) gives both COSMs' routine pick (0x894eef70) and the TVA (0x894f50e0)
    // OSC 1's alone, so a stereo OSC 2 under a mono OSC 1 goes through the mono routines,
    // which read L only and write it to both (XT_COSM_MAIN feeds them L and R apart).
    // The MOD takes both flags.  The TVA stores its flag and never reads it: its render
    // (0x894f5720) reads L and R apart, with the flag either way.
    c.hook(0x894eef70, [&](Sh4& m) { if (nCosm < 2) flagCosm[nCosm++] = m.r[5]; m.ret(m.r[5]); });
    c.hook(0x894f50e0, [&](Sh4& m) { flagTva = m.r[6]; m.ret(m.r[5]); });
    for (int w1 = -1; w1 < 2; ++w1)
        for (int w2 = 0; w2 < 2; ++w2) {
            c.write(TB, std::vector<uint8_t>(0x800, 0).data(), 0x800);
            c.wr32(TB + 4, 0xffffffffu);
            for (uint32_t i = 1; i < 8; ++i) c.wr32(TB + 0x24 + (i << 5) + 0x10, 1);
            const uint32_t oscBlock[2] = { TB + 0x434, TB + 0x508 };
            const PcmWave* wv[2] = { w1 >= 0 ? &pw[w1] : nullptr, &pw[w2] };
            for (int n = 0; n < 2; ++n) {
                if (!wv[n]) continue;
                pcmInput(newPcm(), *wv[n], n);
                c.wr32(oscBlock[n], 2u);
                wf(oscBlock[n] + 0x60, 120.0f);
                if (!c.call(0x894e2f20, { P, oscBlock[n] }, sp)) { std::fprintf(stderr, "flag converter: %s\n", c.error().c_str()); return 1; }
            }
            c.write(MI, z.data(), 0x10);
            if (!c.call(0x894e0920, { MI, TB + 0x5dc }, sp)) { std::fprintf(stderr, "flag MOD: %s\n", c.error().c_str()); return 1; }
            c.wr32(0x89f91c50, 0); c.wr32(0x89f91c54, 0); c.wr32(0x89fa9094, 0);
            flagCosm[0] = flagCosm[1] = flagTva = 0xdeadbeef;
            nCosm = 0;
            if (!c.call(0x894f5e60, { TN, TB }, sp)) { std::fprintf(stderr, "flag note-on: %s\n", c.error().c_str()); return 1; }
            const uint32_t f1 = w1 == 1 ? 1u : 0u, f2 = w2 == 1 ? 1u : 0u;
            const uint32_t modeWant = f1 ? (f2 ? 1u : 2u) : (f2 ? 3u : 0u);
            ++fn;
            if ((flagCosm[0] != f1 || flagCosm[1] != f1 || flagTva != f1 || c.rd32(MODO + 0x38) != modeWant || c.rd32(V2 + 0x960) != f2) && fb++ < 6)
                std::printf("  flags osc 1 %u osc 2 %u: cosm %u %u tva %u mod %u\n", f1, f2, flagCosm[0], flagCosm[1], flagTva, c.rd32(MODO + 0x38));
            for (int n = 0; n < 2; ++n)
                if (!c.call(0x894f1fd0, { tv[n] }, sp)) { std::fprintf(stderr, "flag stop: %s\n", c.error().c_str()); return 1; }
        }
    std::printf("stereo flag at the tone's note-on: %ld combinations, %ld different\n", fn, fb);
    bad += fb;
    {   // the TVA's render: its flag 0 and 1; then R alone changed, which moves R's words of
        // the main pair only (the pair at +8, a send, takes (L + R)/2, and is not modelled)
        constexpr uint32_t TVA = ram + 0x3d000, TOUT = ram + 0x3d800, TIN = ram + 0x3dc00;
        std::vector<float> run[3];
        for (int t = 0; t < 3; ++t) {
            c.write(TVA, z.data(), 0x100);
            c.wr32(TVA + 0x4c, t == 1 ? 1u : 0u);
            for (uint32_t o = 0x20; o < 0x40; o += 4) wf(TVA + o, 0.25f + 0.01f * (float)o);
            for (uint32_t o = 0x68; o < 0x88; o += 4) wf(TVA + o, 0.25f + 0.01f * (float)o);
            wf(TVA + 0x60, 0.75f); wf(TVA + 0x64, 0.75f);
            for (uint32_t i = 0; i < 64; ++i) wf(TIN + 4 * i, (i & 1) ? (t == 2 ? -700.0f : 1000.0f) + (float)i : -500.0f + 3.0f * (float)i);
            c.write(TOUT, std::vector<uint8_t>(0x400, 0).data(), 0x400);
            if (!c.call(0x894f5720, { TVA, TIN, TOUT }, sp)) { std::fprintf(stderr, "tva: %s\n", c.error().c_str()); return 1; }
            for (uint32_t i = 0; i < 256; ++i) run[t].push_back(f32(TOUT + 4 * i));
        }
        long tf = 0, lMoved = 0, rMoved = 0;
        for (uint32_t i = 0; i < 256; ++i) {
            tf += !same(run[0][i], run[1][i]);
            if ((i & 7) < 2 && !same(run[0][i], run[2][i])) ++((i & 1) ? rMoved : lMoved);
        }
        std::printf("TVA render: its flag 0 and 1, %ld words different; R alone changed, %ld of the main pair's L words moved, %ld of its R words\n", tf, lMoved, rMoved);
        bad += tf + lMoved + (rMoved == 0);
    }
    return 0;
}
#endif
