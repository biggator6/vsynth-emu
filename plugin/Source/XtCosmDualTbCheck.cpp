// xt_cosm's check of the Dual Filter and the TB Filter (XtCosmCheck.h; out of XtCosm.cpp in v675).
#ifdef XT_COSM_MAIN
#include "XtCosmCheck.h"
#include <cstdio>
#include <vector>

using namespace xtcosmrig;

// The Dual Filter (block code 12): the converter (0x894dd690) …
XtDualParams XtCosmCheck::dualParams() {
    XtDualParams p;
    p.type = (int)(rnd() % 3);
    p.freq1 = (int)(rnd() % 128); p.kf1 = (int)(rnd() % 41) - 20; p.q1 = (int)(rnd() % 128); p.lfo1 = (int)(rnd() % 127) - 63;
    p.env1 = (int)(rnd() % 127) - 63;
    p.freq2 = (int)(rnd() % 128); p.kf2 = (int)(rnd() % 41) - 20; p.q2 = (int)(rnd() % 128); p.lfo2 = (int)(rnd() % 127) - 63;
    p.env2 = (int)(rnd() % 127) - 63;
    return p;
}

int XtCosmCheck::dualConverter() {
    long xb = 0, xn = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtDualParams p = dualParams();
        const int key = (int)(rnd() % 128), cosm = (int)(rnd() & 1);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int vals[11] = { p.type, p.freq1, p.kf1, p.q1, p.lfo1, p.env1, p.freq2, p.kf2, p.q2, p.lfo2, p.env2 };
        for (int i = 0; i < 11; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894dd690, { IN, OUT }, sp)) { std::fprintf(stderr, "dual converter: %s\n", c.error().c_str()); return 1; }
        const XtDualBlock b = xtDualBlock(p, key, va, vb);
        ++xn;
        const bool ok = c.rd32(OUT) == 12 && (int)c.rd32(OUT + 4) == b.mode && same(f32(OUT + 8), b.cut1) && same(f32(OUT + 0xc), b.env1)
                     && same(f32(OUT + 0x10), b.q1) && same(f32(OUT + 0x18), b.lfo1) && same(f32(OUT + 0x20), b.cut2)
                     && same(f32(OUT + 0x24), b.env2) && same(f32(OUT + 0x28), b.q2) && same(f32(OUT + 0x30), b.lfo2)
                     && c.rd32(OUT + 0x14) == (cosm ? 11u : 9u) && c.rd32(OUT + 0x2c) == (cosm ? 12u : 10u)
                     && c.rd32(OUT + 0x1c) == (cosm ? 4u : 3u) && c.rd32(OUT + 0x34) == (cosm ? 4u : 3u);
        if (!ok && xb++ < 5)
            std::printf("  dual converter key %d: fw cut %.9g %.9g q %.9g %.9g env %.9g %.9g, port %.9g %.9g %.9g %.9g %.9g %.9g\n", key,
                        f32(OUT + 8), f32(OUT + 0x20), f32(OUT + 0x10), f32(OUT + 0x28), f32(OUT + 0xc), f32(OUT + 0x24),
                        b.cut1, b.cut2, b.q1, b.q2, b.env1, b.env2);
    }
    std::printf("dual converter: %ld cases, %ld different\n", xn, xb);
    return counted(xb);
}

// … the start values (0x894ec340), the block (0x894ed5d0, also while the
// note sounds), the 10-ms update (0x894ee6a0) and the filter (0x894fd090)
void XtCosmCheck::writeDual(const XtDualBlock& b) {
    c.wr32(BLK, 12); c.wr32(BLK + 4, (uint32_t)b.mode); wf(BLK + 8, b.cut1); wf(BLK + 0xc, b.env1); wf(BLK + 0x10, b.q1);
    c.wr32(BLK + 0x14, 9); wf(BLK + 0x18, b.lfo1); c.wr32(BLK + 0x1c, 3); wf(BLK + 0x20, b.cut2); wf(BLK + 0x24, b.env2);
    wf(BLK + 0x28, b.q2); c.wr32(BLK + 0x2c, 10); wf(BLK + 0x30, b.lfo2); c.wr32(BLK + 0x34, 3);
}

int XtCosmCheck::dualNotes() {
    long yb = 0, yn = 0, zb = 0, zn = 0;
    for (int g = 0; g < nCases; ++g) {
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200); c.write(BLK, z.data(), 0x80);
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr8(D, 12);                                // slot 1: Filter 1's envelope (EQ) and LFO (LQ); slot 2: Filter 2's
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);
        const int bkey = (int)(rnd() % 128);
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtDualBlock b = xtDualBlock(dualParams(), bkey, bva, bvb);
        writeDual(b);
        const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1), e1O = frnd(-1, 1), e2O = frnd(-1, 1);
        const float r1 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2);
        const uint32_t s0 = sp - 16;
        c.wr32(s0, EQ); c.wr32(s0 + 4, LQ); c.wr32(s0 + 8, EC); c.wr32(s0 + 12, LC);
        if (!c.call(0x894ec340, { OBJ, BLK, D, OBJ }, s0)) { std::fprintf(stderr, "dual start: %s\n", c.error().c_str()); return 1; }
        wf(OBJ + 0x104, e1O); wf(OBJ + 0x108, e2O); wf(OBJ + 0x10c, l1); wf(OBJ + 0x110, l2);
        if (!c.call(0x894ed5d0, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "dual block: %s\n", c.error().c_str()); return 1; }
        wf(OBJ + 0x11c, 4.0f * r1); wf(OBJ + 0x120, 4.0f * r2);
        XtCosmDual port;
        port.noteOn(b, e1S, e1O, r1, l1, e2S, e2O, r2, l2);
        float o1 = e1O, o2 = e2O, ol1 = l1, ol2 = l2;  // the outputs the object holds (+0x104…)
        ++yn;
        if ((!same(f32(D + 0xbc), port.c1()) || !same(f32(D + 0xc0), port.c2()) || !same(f32(OBJ + 0xfc), port.target1())
             || !same(f32(OBJ + 0x100), port.target2()) || (int)c.rd32(OBJ + 0x14) != b.mode) && yb++ < 5)
            std::printf("  dual note-on %d: fw c %.9g %.9g t %.9g %.9g, port %.9g %.9g %.9g %.9g\n", g, f32(D + 0xbc), f32(D + 0xc0),
                        f32(OBJ + 0xfc), f32(OBJ + 0x100), port.c1(), port.c2(), port.target1(), port.target2());
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13) {                                   // an update every 10 ms
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                const float nr1 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                c.fb[0][4] = 0;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "dual update: %s\n", c.error().c_str()); return 1; }
                port.update(o1, nr1, ol1, o2, nr2, ol2);
                ++yn;
                if ((!same(f32(OBJ + 0xfc), port.target1()) || !same(f32(OBJ + 0x100), port.target2())) && yb++ < 5)
                    std::printf("  dual update %d.%d: fw %.9g %.9g port %.9g %.9g\n", g, blkN, f32(OBJ + 0xfc), f32(OBJ + 0x100), port.target1(), port.target2());
            } else if (blkN % 14 == 6 && (rnd() & 1)) {               // a parameter change while the note sounds: a new block
                const XtDualBlock nb = xtDualBlock(dualParams(), bkey, bva, bvb);
                writeDual(nb);
                if (!c.call(0x894ed5d0, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "dual block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb, o1, ol1, o2, ol2);
                ++yn;
                if ((!same(f32(OBJ + 0xfc), port.target1()) || !same(f32(OBJ + 0x100), port.target2())) && yb++ < 5)
                    std::printf("  dual block %d.%d: fw %.9g %.9g port %.9g %.9g\n", g, blkN, f32(OBJ + 0xfc), f32(OBJ + 0x100), port.target1(), port.target2());
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x894fd090, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "dual filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++zn;
            bool ok = same(f32(D + 0xbc), port.c1()) && same(f32(D + 0xc0), port.c2());
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            for (int i = 0; i < 8; ++i) ok = ok && same(f32(D + 0x1c + 4 * (uint32_t)i), port.state()[i]);
            if (!ok && zb++ < 6)
                std::printf("  dual filter %d block %d mode %d: fw out %.9g c %.9g %.9g s %.9g %.9g, port %.9g %.9g %.9g %.9g %.9g\n", g, blkN,
                            (int)c.rd32(OBJ + 0x14), f32(BUF), f32(D + 0xbc), f32(D + 0xc0), f32(D + 0x1c), f32(D + 0x38), lr[0], port.c1(),
                            port.c2(), port.state()[0], port.state()[7]);
        }
    }
    std::printf("dual start, block and update: %ld cases, %ld different\n", yn, yb);
    std::printf("dual filter: %ld blocks of 32 frames, %ld different\n", zn, zb);
    return counted(yb + zb);
}

// The TB Filter (block code 20): its constants (0x894fc4c0, run at start-up, here before its converter) …
XtTbParams XtCosmCheck::tbParams() {
    XtTbParams p;
    p.lpfCutoff = (int)(rnd() % 128); p.lpfKf = (int)(rnd() % 41) - 20; p.lpfLfo = (int)(rnd() % 127) - 63; p.lpfEnv = (int)(rnd() % 127) - 63;
    p.q = (int)(rnd() % 128); p.qFollow = (int)(rnd() % 127) - 63;
    p.hpfCutoff = (int)(rnd() % 128); p.hpfKf = (int)(rnd() % 41) - 20; p.hpfLfo = (int)(rnd() % 127) - 63; p.hpfEnv = (int)(rnd() % 127) - 63;
    p.gain = (int)(rnd() % 128);
    return p;
}

// … the converter (0x894de110) …
int XtCosmCheck::tbConverter() {
    if (!c.call(0x894fc4c0, {}, sp)) { std::fprintf(stderr, "tb init: %s\n", c.error().c_str()); return 1; }
    long tb = 0, tn = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtTbParams p = tbParams();
        const int key = (int)(rnd() % 128), cosm = (int)(rnd() & 1);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int vals[11] = { p.lpfCutoff, p.lpfKf, p.lpfLfo, p.lpfEnv, p.q, p.qFollow, p.hpfCutoff, p.hpfKf, p.hpfLfo, p.hpfEnv, p.gain };
        for (int i = 0; i < 11; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894de110, { IN, OUT }, sp)) { std::fprintf(stderr, "tb converter: %s\n", c.error().c_str()); return 1; }
        const XtTbBlock b = xtTbBlock(p, key, va, vb);
        ++tn;
        const float fv[16] = { 0, b.gain, b.lcut, b.lkf, b.q, b.qf, b.hcut, b.hkf, b.lenv, 0, b.llfo, 0, b.henv, 0, b.hlfo, 0 };
        bool ok = c.rd32(OUT) == 20 && c.rd8(OUT + 0x40) == (uint8_t)key && c.rd32(OUT + 0x24) == (cosm ? 11u : 9u)
               && c.rd32(OUT + 0x34) == (cosm ? 12u : 10u) && c.rd32(OUT + 0x2c) == (cosm ? 4u : 3u) && c.rd32(OUT + 0x3c) == (cosm ? 4u : 3u);
        for (int i : { 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14 }) ok = ok && same(f32(OUT + 4 * (uint32_t)i), fv[i]);
        if (!ok && tb++ < 5) {
            std::printf("  tb converter key %d:", key);
            for (int i : { 1, 2, 3, 4, 5, 6, 7, 8, 10, 12, 14 }) std::printf(" [%d] %.9g/%.9g", i, f32(OUT + 4 * (uint32_t)i), fv[i]);
            std::printf("\n");
        }
    }
    std::printf("tb converter: %ld cases, %ld different\n", tn, tb);
    return counted(tb);
}

// … the note-on (0x894fc110, 0x894fbd20), the update (0x894ee6a0), new
// blocks while the note sounds (0x894fc110) and the filter (0x89501950)
void XtCosmCheck::writeTb(const XtTbBlock& b) {
    c.wr32(BLK, 20); wf(BLK + 4, b.gain); wf(BLK + 8, b.lcut); wf(BLK + 0xc, b.lkf); wf(BLK + 0x10, b.q); wf(BLK + 0x14, b.qf);
    wf(BLK + 0x18, b.hcut); wf(BLK + 0x1c, b.hkf); wf(BLK + 0x20, b.lenv); c.wr32(BLK + 0x24, 9); wf(BLK + 0x28, b.llfo); c.wr32(BLK + 0x2c, 3);
    wf(BLK + 0x30, b.henv); c.wr32(BLK + 0x34, 10); wf(BLK + 0x38, b.hlfo); c.wr32(BLK + 0x3c, 3); c.wr32(BLK + 0x40, (uint32_t)b.key);
}

bool XtCosmCheck::tbSame(const XtCosmTb& port, bool states) {
    bool ok = true;
    for (int i = 0; i < 4; ++i) ok = ok && same(f32(D + 0x1c + 4 * (uint32_t)i), port.coef()[i]) && same(f32(D + 0x3c + 4 * (uint32_t)i), port.target()[i]);
    for (int i = 0; i < 3; ++i) ok = ok && same(f32(D + 0x5c + 4 * (uint32_t)i), port.coef()[4 + i]) && same(f32(D + 0x78 + 4 * (uint32_t)i), port.target()[4 + i]);
    if (states)
        for (int i = 0; i < 4; ++i) ok = ok && same(f32(D + 0x2c + 4 * (uint32_t)i), port.lpState()[i]) && same(f32(D + 0x68 + 4 * (uint32_t)i), port.hpState()[i]);
    return ok;
}

int XtCosmCheck::tbNotes() {
    long ob = 0, on = 0, fb = 0, fn = 0;
    for (int g = 0; g < nCases; ++g) {
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200); c.write(BLK, z.data(), 0x80);
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr8(D, 20);                                // slot 1: the LPF's envelope (EQ) and LFO (LQ); slot 2: the HPF's
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);
        const int bkey = (int)(rnd() % 128);
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtTbBlock b = xtTbBlock(tbParams(), bkey, bva, bvb);
        writeTb(b);
        float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = frnd(-1, 1), ol2 = frnd(-1, 1);
        wf(OBJ + 0x104, o1); wf(OBJ + 0x108, o2); wf(OBJ + 0x10c, ol1); wf(OBJ + 0x110, ol2);
        if (!c.call(0x894fc110, { OBJ, BLK + 4 }, sp) || !c.call(0x894fbd20, { OBJ }, sp)) { std::fprintf(stderr, "tb note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmTb port;
        port.noteOn(b, o1, ol1, o2, ol2);
        ++on;
        if (!tbSame(port, true) && ob++ < 5)
            std::printf("  tb note-on %d: fw c %.9g %.9g %.9g %.9g t %.9g %.9g, port c %.9g %.9g %.9g %.9g t %.9g %.9g\n", g, f32(D + 0x1c), f32(D + 0x20),
                        f32(D + 0x24), f32(D + 0x28), f32(D + 0x78), f32(D + 0x7c), port.coef()[0], port.coef()[1], port.coef()[2], port.coef()[3],
                        port.target()[4], port.target()[5]);
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13) {                                   // an update every 10 ms
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, 1.0f / 32.0f); wf(EC + 0x54, 1.0f / 32.0f);
                c.fb[0][4] = 0;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "tb update: %s\n", c.error().c_str()); return 1; }
                port.update(o1, ol1, o2, ol2);
                ++on;
                if (!tbSame(port, false) && ob++ < 5)
                    std::printf("  tb update %d.%d: fw t %.9g %.9g %.9g %.9g port %.9g %.9g %.9g %.9g\n", g, blkN, f32(D + 0x3c), f32(D + 0x40), f32(D + 0x44),
                                f32(D + 0x48), port.target()[0], port.target()[1], port.target()[2], port.target()[3]);
            } else if (blkN % 14 == 6 && (rnd() & 1)) {               // a parameter change while the note sounds
                const XtTbBlock nb = xtTbBlock(tbParams(), bkey, bva, bvb);
                writeTb(nb);
                if (!c.call(0x894fc110, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "tb block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb, o1, ol1, o2, ol2);
                ++on;
                if (!tbSame(port, false) && ob++ < 5)
                    std::printf("  tb block %d.%d: fw t %.9g %.9g port %.9g %.9g\n", g, blkN, f32(D + 0x3c), f32(D + 0x48), port.target()[0], port.target()[3]);
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x89501950, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "tb filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++fn;
            bool ok = tbSame(port, true);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            if (!ok && fb++ < 6)
                std::printf("  tb filter %d block %d: fw out %.9g %.9g c %.9g s %.9g h %.9g, port %.9g %.9g %.9g %.9g %.9g\n", g, blkN, f32(BUF), f32(BUF + 248),
                            f32(D + 0x1c), f32(D + 0x2c), f32(D + 0x68), lr[0], lr[62], port.coef()[0], port.lpState()[0], port.hpState()[0]);
        }
    }
    std::printf("tb note-on, block and update: %ld cases, %ld different\n", on, ob);
    std::printf("tb filter: %ld blocks of 32 frames, %ld different\n", fn, fb);
    return counted(ob + fb);
}
#endif
