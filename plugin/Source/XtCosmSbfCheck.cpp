// xt_cosm's check of the Side Band Filters (XtCosmCheck.h; out of XtCosm.cpp in v675).
#ifdef XT_COSM_MAIN
#include "XtCosmCheck.h"
#include "XtFloat.h"
#include "XtOsc.h"
#include <cstring>
#include <cstdio>
#include <vector>

using namespace xtcosmrig;
using namespace xtf;

// The Side Band Filters (block codes 7 and 8): the keyfollow tables by
// the firmware's powf (0x8952ff9c), the converters (0x894dd0a0,
// 0x894dd2c0), then as the Comb: the note-on, updates, new blocks
// (0x894ed1a0, 0x894ed2a0) and the filters (0x89500640, 0x89500d40), both
// buffers compared; the words before the second buffer stay 0
int XtCosmCheck::sbfTables() {
    std::vector<float> sq(41 * 128), ks(41 * 128);
    for (int i = 0; i < 41; ++i)
        for (int key = 0; key < 128; ++key) {
            const float x = div(div(mul(flt(key - 60), flt((i - 20) * 10)), 100.0f), 12.0f), e = div(flt((i - 20) * 10 * (key - 60)), 1200.0f);
            const float two = 2.0f;
            uint32_t u;
            std::memcpy(&u, &x, 4); c.fb[0][4] = u; std::memcpy(&u, &two, 4); c.fb[0][5] = u;
            if (!c.call(0x8952ff9c, {}, sp)) { std::fprintf(stderr, "powf: %s\n", c.error().c_str()); return 1; }
            std::memcpy(&sq[(size_t)(i * 128 + key)], &c.fb[0][0], 4);
            std::memcpy(&u, &two, 4); c.fb[0][4] = u; std::memcpy(&u, &e, 4); c.fb[0][5] = u;
            if (!c.call(0x8952ff9c, {}, sp)) { std::fprintf(stderr, "powf: %s\n", c.error().c_str()); return 1; }
            std::memcpy(&ks[(size_t)(i * 128 + key)], &c.fb[0][0], 4);
        }
    xtCosmSetKeySquares(sq.data());
    xtOscSetTimeKeyScales(ks.data());
    return 0;
}

XtSbfParams XtCosmCheck::sbfParams(bool second) {
    XtSbfParams p;
    p.second = second;
    p.hpf = (int)(rnd() % 128); p.q = (int)(rnd() % 128); p.lpf = (int)(rnd() % 128); p.lpfKf = (int)(rnd() % 41) - 20;
    p.subDetune = (int)(rnd() % 201) - 100; p.octave = (int)(rnd() % 3); p.detune = (int)(rnd() % 201) - 100;
    p.detuneLfo = (int)(rnd() % 127) - 63; p.detuneOwn = (int)(rnd() % 127) - 63; p.detuneEnv = (int)(rnd() % 127) - 63;
    p.width = (int)(rnd() % 128); p.widthKf = (int)(rnd() % 41) - 20; p.widthLfo = (int)(rnd() % 127) - 63;
    p.widthOwn = (int)(rnd() % 127) - 63; p.widthEnv = (int)(rnd() % 127) - 63;
    if (rnd() % 4 == 0) p.width = (rnd() & 1) ? 0 : 127;
    return p;
}

// the block as each converter lays it out
void XtCosmCheck::writeSbf(const XtSbfBlock& b, int cosm) {
    std::vector<uint8_t> z(0x48, 0);
    c.write(BLK, z.data(), 0x48);
    const uint32_t o = b.second ? 4 : 0;
    c.wr32(BLK, b.second ? 8 : 7); c.wr8(BLK + 4, (uint8_t)b.octave);
    if (b.second) wf(BLK + 8, b.q);
    wf(BLK + o + 8, b.detune); wf(BLK + o + 0xc, b.detuneEnv); c.wr32(BLK + o + 0x10, cosm ? 12 : 10); wf(BLK + o + 0x14, b.detuneLfo);
    c.wr32(BLK + o + 0x18, cosm ? 4 : 3); wf(BLK + o + 0x1c, b.detuneOwn); wf(BLK + o + 0x20, b.width); wf(BLK + o + 0x24, b.widthEnv);
    c.wr32(BLK + o + 0x28, cosm ? 11 : 9); wf(BLK + o + 0x2c, b.widthLfo); c.wr32(BLK + o + 0x30, cosm ? 4 : 3); wf(BLK + o + 0x34, b.widthOwn);
    if (b.second) { wf(BLK + 0x3c, b.lpf); wf(BLK + 0x40, 1.0f); }
    else { wf(BLK + 0x38, b.hpf); wf(BLK + 0x3c, b.lpf); wf(BLK + 0x40, b.subDetune); wf(BLK + 0x44, 1.0f); }
}

int XtCosmCheck::sbfConverter() {
    long sb[2] = {}, sn[2] = {};
    for (int k = 0; k < 200000; ++k) {
        const bool second = (k & 1) != 0;
        const XtSbfParams p = sbfParams(second);
        const int cosm = (int)(rnd() & 1), key = (int)(rnd() % 128);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int v1[14] = { p.hpf, p.lpf, p.lpfKf, p.subDetune, p.octave, p.detune, p.detuneLfo, p.detuneOwn, p.detuneEnv,
                             p.width, p.widthKf, p.widthLfo, p.widthOwn, p.widthEnv };
        const int v2[13] = { p.q, p.lpf, p.lpfKf, p.octave, p.detune, p.detuneLfo, p.detuneOwn, p.detuneEnv,
                             p.width, p.widthKf, p.widthLfo, p.widthOwn, p.widthEnv };
        for (int i = 0; i < (second ? 13 : 14); ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)(second ? v2[i] : v1[i]));
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(second ? 0x894dd2c0 : 0x894dd0a0, { IN, OUT }, sp)) { std::fprintf(stderr, "sbf converter: %s\n", c.error().c_str()); return 1; }
        const XtSbfBlock b = xtSbfBlock(p, key, va, vb);
        writeSbf(b, cosm);
        ++sn[second];
        std::vector<uint8_t> fw(0x48), pt(0x48);
        c.read(OUT, fw.data(), 0x48); c.read(BLK, pt.data(), 0x48);
        if (fw != pt && sb[second]++ < 5) {
            std::printf("  sbf%d converter key %d:", second ? 2 : 1, key);
            for (uint32_t i = 0; i < 0x48; i += 4)
                if (c.rd32(OUT + i) != c.rd32(BLK + i)) std::printf(" +%02x fw %08x port %08x", i, c.rd32(OUT + i), c.rd32(BLK + i));
            std::printf("\n");
        }
    }
    std::printf("sbf1 converter: %ld cases, %ld different\n", sn[0], sb[0]);
    std::printf("sbf2 converter: %ld cases, %ld different\n", sn[1], sb[1]);
    return counted(sb[0] + sb[1]);
}

bool XtCosmCheck::sbfSame(const XtCosmSbf& port, bool second) {
    bool ok = same(f32(D + 0xbc), port.delay()) && same(f32(D + 0xd8), port.newDelay()) && same(f32(D + 0xc0), port.width())
           && same(f32(D + 0x8c), port.gain()) && same(f32(D + 0xe4), port.progress()) && same(f32(D + 0xa4), port.detuneTarget())
           && same(f32(D + 0xa8), port.widthTarget()) && same(f32(D + (second ? 0x98 : 0xa0)), port.level())
           && same(f32(D + 0x90), port.slews()[0]) && same(f32(D + 0x94), port.slews()[1]) && same(f32(D + 0xcc), port.slews()[3])
           && same(f32(D + 0xd0), port.slews()[4]) && same(f32(D + 0xdc), port.fractions()[0]) && same(f32(D + 0x34), port.dc())
           && (int)c.rd32(D + 4) == port.writeIndex();
    if (!second) ok = ok && same(f32(D + 0x98), port.slews()[2]) && same(f32(D + 0xe0), port.fractions()[1]);
    for (uint32_t i = 0; i < (second ? 4u : 6u); ++i) ok = ok && same(f32(D + 0x1c + 4 * i), port.state()[i]);
    return ok;
}

int XtCosmCheck::sbfNotes() {
    long nb[2] = {}, nn[2] = {}, pb[2] = {}, pn[2] = {};
    for (int g = 0; g < nCases; ++g) {
        const bool second = (g & 1) != 0;
        const int cosm = (int)(rnd() & 1);
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        for (uint32_t bI = 0; bI < 4; ++bI)
            for (uint32_t i = 0; i < 3267; ++i) wf(CB[bI] + 4 * i, frnd(-1, 1));                    // the last note's junk
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // slot 1 Detune's, slot 2 Width's
        float pitch = pitchOf();
        const float root = xtCosmRootHz((int)(rnd() % 128), (rnd() % 4) == 0);
        wf(OBJ, pitch); wf(OBJ + 4, root);
        const int key = (int)(rnd() % 128);
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtSbfBlock b = xtSbfBlock(sbfParams(second), key, bva, bvb);
        writeSbf(b, cosm);
        const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1);
        float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = l1, ol2 = l2;
        const float r1 = frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2); wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2);
        wf(EQ + 0x54, r1); wf(EC + 0x54, r2);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "sbf note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmSbf port;
        port.noteOn(b, pitch, root, e1S, o1, r1, l1, e2S, o2, r2, l2);
        ++nn[second];
        bool ok0 = sbfSame(port, second);
        for (uint32_t i = 0; i < 3267; ++i) ok0 = ok0 && f32(CB[0] + 4 * i) == 0.0f && f32(CB[1] + 4 * i) == 0.0f;
        if (!ok0 && nb[second]++ < 5)
            std::printf("  sbf%d note-on %d: fw delay %.9g w %.9g gain %.9g frac %.9g %.9g wt %.9g, port %.9g %.9g %.9g %.9g %.9g %.9g\n", second ? 2 : 1, g,
                        f32(D + 0xbc), f32(D + 0xc0), f32(D + 0x8c), f32(D + 0xdc), f32(D + 0xe0), f32(D + 0xa8), port.delay(), port.width(), port.gain(),
                        port.fractions()[0], port.fractions()[1], port.widthTarget());
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13 || blkN % 14 == 3) {                  // updates, the pitch moving
                if (rnd() % 3) pitch = (rnd() & 1) ? pitchOf() : mul(pitch, frnd(0.98f, 1.02f));
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                const float nr1 = frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                uint32_t pbits; std::memcpy(&pbits, &pitch, 4);
                c.fb[0][4] = pbits;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "sbf update: %s\n", c.error().c_str()); return 1; }
                port.update(pitch, o1, nr1, ol1, o2, nr2, ol2);
                ++nn[second];
                if (!sbfSame(port, second) && nb[second]++ < 5)
                    std::printf("  sbf%d update %d.%d: fw dt %.9g wt %.9g, port %.9g %.9g\n", second ? 2 : 1, g, blkN, f32(D + 0xa4), f32(D + 0xa8),
                                port.detuneTarget(), port.widthTarget());
            } else if (blkN % 14 == 8 && (rnd() & 1)) {               // a parameter change while the note sounds
                const XtSbfBlock nb2 = xtSbfBlock(sbfParams(second), key, bva, bvb);
                writeSbf(nb2, cosm);
                if (!c.call(second ? 0x894ed2a0 : 0x894ed1a0, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "sbf block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb2, o1, ol1, o2, ol2);
                ++nn[second];
                if (!sbfSame(port, second) && nb[second]++ < 5)
                    std::printf("  sbf%d block %d.%d: fw dt %.9g wt %.9g, port %.9g %.9g\n", second ? 2 : 1, g, blkN, f32(D + 0xa4), f32(D + 0xa8),
                                port.detuneTarget(), port.widthTarget());
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(second ? 0x89500d40 : 0x89500640, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "sbf filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++pn[second];
            bool ok = sbfSame(port, second);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            for (uint32_t i = 0; i < 3267; ++i) ok = ok && same(f32(CB[0] + 4 * i), port.buffer(0)[i]) && same(f32(CB[1] + 4 * i), port.buffer(1)[i]);
            if (!ok && pb[second]++ < 6)
                std::printf("  sbf%d filter %d block %d: fw out %.9g %.9g delay %.9g new %.9g w %.9g g %.9g p %.9g lev %.9g, port %.9g %.9g %.9g %.9g %.9g %.9g %.9g %.9g\n",
                            second ? 2 : 1, g, blkN, f32(BUF), f32(BUF + 248), f32(D + 0xbc), f32(D + 0xd8), f32(D + 0xc0), f32(D + 0x8c), f32(D + 0xe4),
                            f32(D + (second ? 0x98 : 0xa0)), lr[0], lr[62], port.delay(), port.newDelay(), port.width(), port.gain(), port.progress(), port.level());
        }
    }
    for (int t = 0; t < 2; ++t) {
        std::printf("sbf%d note-on, block and update: %ld cases, %ld different\n", t + 1, nn[t], nb[t]);
        std::printf("sbf%d filter: %ld blocks of 32 frames, %ld different\n", t + 1, pn[t], pb[t]);
    }
    return counted(nb[0] + nb[1] + pb[0] + pb[1]);
}
#endif
