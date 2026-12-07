// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): PCM on OSC 2: the waves, the rig, a voice's input and loop.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

XtAnalogCheck::PcmKnobs XtAnalogCheck::newPcm() {
    PcmKnobs k;
    k.key = 24 + (int)(rnd() % 80); k.key2 = (int)(rnd() % 128); k.vel = 1 + (int)(rnd() % 127);
    k.coarse = (int)(rnd() % 25) - 12; k.kf = (rnd() & 1) ? 1000 : (int)(rnd() % 41) * 100 - 2000; k.fine = (int)(rnd() % 1001) - 500;
    k.gainDb = (int)(rnd() % 25) - 12; k.level = (int)(rnd() % 128); k.levelKf = (int)(rnd() % 41) * 10 - 200; k.levelLfo = (int)(rnd() % 127) - 63;
    k.velCurve = (int)(rnd() % 8); k.velSens = (int)(rnd() % 127) - 63;
    k.pitch = (int)(rnd() % 61) - 30; k.pEnv = (int)(rnd() % 61) - 30; k.pLfo = (int)(rnd() % 61) - 30;
    k.time = (int)(rnd() % 127) - 63; k.offset = (int)(rnd() % 3); k.timeKf = (int)(rnd() % 41) * 10 - 200; k.tEnv = (int)(rnd() % 127) - 63; k.tLfo = (int)(rnd() % 127) - 63;
    k.formant = (int)(rnd() % 127) - 63; k.formantKf = (int)(rnd() % 41) * 10 - 200; k.fEnv = (int)(rnd() % 127) - 63; k.fLfo = (int)(rnd() % 127) - 63;
    k.energy = (rnd() & 1) ? 0 : (int)(rnd() % 128);
    k.orig = 40 + (int)(rnd() % 50);
    return k;
}

void XtAnalogCheck::pcmInput(const PcmKnobs& k, const PcmWave& W, int osc, bool loop, bool robot) {
    c.write(P, z.data(), 0x100); c.write(part, z.data(), 0x200);
    c.wr8(P + 2, (uint8_t)osc); c.wr8(P + 3, (uint8_t)k.key); c.wr8(P + 4, (uint8_t)k.vel); c.wr8(P + 0xa, (uint8_t)(int8_t)k.gainDb);
    c.wr8(P + 0xc, (uint8_t)(int8_t)k.pitch); c.wr16(P + 0xe, (uint16_t)(int16_t)k.kf); c.wr8(P + 0x10, (uint8_t)(int8_t)k.pLfo); c.wr8(P + 0x11, (uint8_t)(int8_t)k.pEnv);
    c.wr8(P + 0x1c, (uint8_t)k.level); c.wr16(P + 0x1e, (uint16_t)(int16_t)k.levelKf); c.wr8(P + 0x20, (uint8_t)(int8_t)k.levelLfo);
    c.wr8(P + 0x21, (uint8_t)xtVelCurve(k.velCurve)); c.wr16(P + 0x22, (uint16_t)(int16_t)xtVelSens(k.velSens));
    c.wr8(P + 0x48, (uint8_t)(int8_t)k.time); c.wr16(P + 0x4a, (uint16_t)(int16_t)k.timeKf); c.wr8(P + 0x4c, (uint8_t)(int8_t)k.tLfo); c.wr8(P + 0x4d, (uint8_t)(int8_t)k.tEnv);
    c.wr8(P + 0x52, (uint8_t)(int8_t)k.formant); c.wr16(P + 0x54, (uint16_t)(int16_t)k.formantKf); c.wr8(P + 0x56, (uint8_t)(int8_t)k.fLfo); c.wr8(P + 0x57, (uint8_t)(int8_t)k.fEnv);
    c.wr8(P + 0x5d, robot ? 1 : 0); c.wr8(P + 0x5f, loop ? 1 : 0); c.wr8(P + 0x60, 1); c.wr8(P + 0x61, (uint8_t)k.offset); c.wr8(P + 0x62, (uint8_t)k.energy);
    c.wr16(P + 0x68, (uint16_t)(int16_t)k.coarse); c.wr32(P + 0x70, (uint32_t)(int32_t)k.fine); c.wr8(P + 0x7c, (uint8_t)k.key2);
    c.wr8(P + 0x84, 127); c.wr8(P + 0x86, 127); c.wr8(P + 0x87, (uint8_t)W.type); c.wr8(P + 0x88, (uint8_t)k.orig);
    c.wr32(P + 0x8c, W.ch == 2 ? 1u : 0u); c.wr8(P + 0x90, 1); c.wr32(P + 0x9c, (uint32_t)W.frames);
    const uint32_t ptrs[12] = { W.vp, W.samp, W.band[0], W.band[1], W.band[2], W.band[3], W.band[4], 0, W.hdr, 0, W.tune, W.cache };
    for (uint32_t i = 0; i < 12; ++i) c.wr32(P + 0xac + 4 * i, ptrs[i]);
    c.wr32(P + 0xdc, part);
}

// A wave's loop, in its record and cached events, or none (the end points past every position)
void XtAnalogCheck::pcmLoop(const PcmWave& W, const XtLoop& l) {
    c.write(W.cache, std::vector<uint8_t>(0x2d0, 0).data(), 0x2d0);
    c.write(W.tune, z.data(), 0x20);
    if (!l.on) { c.wr32(W.cache + 0x16c, 0x7fffffff); c.wr32(W.cache + 0xb8, 0x7fffffff); return; }
    c.wr32(W.tune + 4, (uint32_t)l.fwdStart); c.wr32(W.tune + 8, (uint32_t)l.fwdEnd);
    c.wr32(W.tune + 0xc, (uint32_t)l.bwdEnd); c.wr32(W.tune + 0x10, (uint32_t)l.bwdStart);
    c.wr8(W.tune + 0x18, (uint8_t)l.fwdMode); c.wr8(W.tune + 0x19, (uint8_t)l.bwdMode);
    if (W.type == 1) {
        std::vector<uint8_t> v;
        uint8_t ev[4][kXtFwSoloEventBytes];
        xtFwSoloImage(W.recs, W.frames, W.ch, l, v, ev);
        for (uint32_t i = 0; i < 4; ++i) c.write(W.cache + 0xb4 * i, ev[i], kXtFwSoloEventBytes);
    } else {
        uint8_t ev[4][kXtMbLoopEventBytes];
        if (xtMbLoopEvents(W.w, l, ev))
            for (uint32_t i = 0; i < 4; ++i) c.write(W.cache + (uint32_t)kXtMbLoopEventBytes * i, ev[i], kXtMbLoopEventBytes);
    }
}

int XtAnalogCheck::pcmRig() {
    // PCM on OSC 2.  Real encoded waves in the interpreter's memory, each OSC with
    // its own: the VariPhrase converter (0x894e2f20) with the kind its note-time
    // twin (0x894e2d20) gives, the binding, the voice setup and note-on (0x894f21c0,
    // 0x894f3110), the install (0x894f3660), the MOD, the updates (0x894f2090) and
    // the tone's render, with the COSM sections and the TVA stubbed.  Compared every
    // block: the five values the update moves, both buffers and the mix.  OSC 1 is
    // off, analog (X-MOD among them, reading OSC 2's PCM) or PCM.  All bit for bit,
    // the players included.  Energy, which only a new block moves, changes
    // during some notes; some loop, some SOLO notes are Robot Voice, and on some
    // the MOD is RING, FM, ENV RING or OSC SYNC.
    // the stubs this pass runs on, whatever the passes before it left
    c.hook(0x894f5570, [](Sh4& m) { m.ret(0); });
    c.hook(STUB, [](Sh4& m) { m.ret(0); });
    c.wr32(TN + 0x14d0, STUB); c.wr32(TN + 0x1634, STUB);
    if (!xtMbLoadTables(argv[1]) || !xtEnvLoadTables(argv[1])) { std::fprintf(stderr, "pcm: player tables\n"); return 1; }
    {
        std::vector<float> v;
        if (!xtFwOscTimeKeyScales(v)) { std::fprintf(stderr, "pcm: time key scales\n"); return 1; }
        xtOscSetTimeKeyScales(v.data());
        if (!xtFwOscPitchRatios(v)) { std::fprintf(stderr, "pcm: pitch ratios\n"); return 1; }
        xtOscSetPitchRatios(v.data());
    }
    c.mapRam(kWaves2, 0x2000000);
    xtFwHookBandReads(c, bandReads);
    {
        uint32_t next = kWaves2;
        auto place = [&](const void* d, size_t n) {
            const uint32_t a = next;
            if (d) c.write(a, d, n);
            next = (a + (uint32_t)n + kXtFwWavePad + 0xfffu) & ~0xfffu;   // zeros between: reads past a band find what the port's do
            return a;
        };
        const int types[kPw] = { 3, 3, 5, 5, 1, 1 };
        for (int i = 0; i < kPw; ++i) {
            PcmWave& W = pw[i];
            W.type = types[i]; W.ch = 1 + (i & 1); W.frames = kPwFrames;
            W.pcm.resize((size_t)(W.frames * W.ch));
            uint32_t n = 0x9e3779b9u + (uint32_t)i;
            for (long t = 0; t < W.frames; ++t) {
                const double burst = std::exp(-(double)(t % 2000) / 700.0);
                for (int k = 0; k < W.ch; ++k) {
                    n = n * 1664525u + 1013904223u;
                    const double p = 2.0 * 3.14159265358979 * (double)t;
                    const double x = 9000.0 * std::sin(p / (97.0 + 13.0 * k + 5.0 * i)) + 3500.0 * std::sin(p / (31.0 + 7.0 * k)) + 400.0 * ((double)(n >> 16) / 32768.0 - 1.0);
                    W.pcm[(size_t)(t * W.ch + k)] = (int16_t)(x * (0.35 + burst));
                }
            }
            if (W.type == 1) {
                if (!xtFwSoloEncode(W.pcm.data(), (int)W.frames, W.recs, W.ch) || W.recs.size() < 2) { std::fprintf(stderr, "pcm: solo encode\n"); return 1; }
                XtSoloPlan& Q = W.plan;
                Q.in.resize((size_t)W.frames);
                if (W.ch == 2) Q.inR.resize((size_t)W.frames);
                for (long t = 0; t < W.frames; ++t) {
                    Q.in[(size_t)t] = (float)W.pcm[(size_t)(t * W.ch)] / 32768.0f;
                    if (W.ch == 2) Q.inR[(size_t)t] = (float)W.pcm[(size_t)(2 * t + 1)] / 32768.0f;
                }
                const size_t nc = W.recs.size();
                Q.segStart.resize(nc); Q.segLen.resize(nc); Q.voiced.resize(nc); Q.info.resize(nc);
                for (size_t r = 0; r < nc; ++r) {
                    Q.segStart[r] = W.recs[r].start16 / 16.0;
                    const double end = r + 1 < nc ? W.recs[r + 1].start16 / 16.0 : (double)W.frames;
                    Q.segLen[r] = std::max(1.0 / 16.0, end - Q.segStart[r]);
                    Q.voiced[r] = (W.recs[r].info & 4) != 0;
                    Q.info[r] = W.recs[r].info;
                }
                uint8_t ev[4][kXtFwSoloEventBytes];
                xtFwSoloImage(W.recs, W.frames, W.ch, XtLoop{}, W.vpdt, ev);
                W.vp = place(W.vpdt.data(), W.vpdt.size());
                W.samp = place(W.pcm.data(), W.pcm.size() * 2);
            } else {
                if (!xtFwEncodeMulti(W.type, W.pcm.data(), W.frames, W.ch, W.vpdt, 64) || !xtFwLoadBands(W.type, W.pcm.data(), W.frames, W.ch, W.bands)) {
                    std::fprintf(stderr, "pcm: band encode\n");
                    return 1;
                }
                W.w.vpdt = W.vpdt.data(); W.w.vpdtBytes = W.vpdt.size();
                xtMbAttach(W.bands, W.w);
                W.vp = place(W.vpdt.data(), W.vpdt.size());
                W.samp = place(W.bands.buf[0].data(), W.bands.buf[0].size() * 2);
                bandReads.add(W.samp, W.bands.buf[0].size() * 2);
                for (int k = 0; k < 5; ++k) {
                    W.band[k] = place(W.bands.buf[k + 1].data(), W.bands.buf[k + 1].size() * 2);
                    bandReads.add(W.band[k], W.bands.buf[k + 1].size() * 2);
                }
            }
            W.hdr = place(nullptr, 0x100);
            W.tune = place(nullptr, 0x100);
            W.cache = place(nullptr, 0x400);
            c.wr8(W.hdr + 2, W.ch == 2 ? 1 : 0);
            c.wr16(W.hdr + 8, 44000);                         // the rate ratio (+0x990) comes out 1
            c.wr8(W.hdr + 0xa, 60);
            c.wr32(W.hdr + 0x1c, (uint32_t)kPwTempo);
            c.wr32(W.cache + 0x16c, 0x7fffffff); c.wr32(W.cache + 0xb8, 0x7fffffff);   // no loop points or cache bounds
            wf(W.cache + 0x2d0, 1.0f);
            if (W.type != 1) std::printf("pcm wave %d: type %d, %d channel(s), %zu bytes of vpdt\n", i, W.type, W.ch, W.vpdt.size());
            else std::printf("pcm wave %d: type 1, %d channel(s), %zu records\n", i, W.ch, W.recs.size());
        }
    }
    c.hook(0x894f6d78, [&](Sh4& m) { mask2 = m.r[0]; m.r[6] = m.r[0]; m.pc += 2; });
    // the ramps the voice's constructor (0x894f1f50) makes for Time Trip: types 2 and 1, their value 1 when idle
    for (uint32_t Vn : { V1, V2 }) { c.wr32(Vn + 0x8c8, 2); c.wr32(Vn + 0x910, 1); }
    return 0;
}
#endif
