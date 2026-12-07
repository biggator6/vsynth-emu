// xt_cosm's check of the Comb Filter and the Resonator (XtCosmCheck.h; out of XtCosm.cpp in v675).
#ifdef XT_COSM_MAIN
#include "XtCosmCheck.h"
#include "XtFloat.h"
#include <cstring>
#include <cstdio>
#include <vector>

using namespace xtcosmrig;
using namespace xtf;

// The Comb Filter (block code 9): the converter (0x894dd4f0) …
XtCombParams XtCosmCheck::combParams() {
    XtCombParams p;
    p.octave = (int)(rnd() % 5); p.detune = (int)(rnd() % 201) - 100; p.detuneLfo = (int)(rnd() % 127) - 63;
    p.detuneEnv = (int)(rnd() % 127) - 63; p.tone = (int)(rnd() % 128); p.toneLfo = (int)(rnd() % 127) - 63; p.toneEnv = (int)(rnd() % 127) - 63;
    return p;
}

int XtCosmCheck::combConverter() {
    long kb = 0, kn = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtCombParams p = combParams();
        const int cosm = (int)(rnd() & 1);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)(rnd() % 128));
        const int vals[7] = { p.octave, p.detune, p.detuneLfo, p.detuneEnv, p.tone, p.toneLfo, p.toneEnv };
        for (int i = 0; i < 7; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894dd4f0, { IN, OUT }, sp)) { std::fprintf(stderr, "comb converter: %s\n", c.error().c_str()); return 1; }
        const XtCombBlock b = xtCombBlock(p, va, vb);
        ++kn;
        const bool ok = c.rd32(OUT) == 9 && (int)(int8_t)c.rd8(OUT + 4) == b.octave && same(f32(OUT + 8), b.tone) && same(f32(OUT + 0xc), b.toneEnv)
                     && same(f32(OUT + 0x14), b.toneLfo) && same(f32(OUT + 0x1c), b.detune) && same(f32(OUT + 0x20), b.detuneEnv)
                     && same(f32(OUT + 0x28), b.detuneLfo) && c.rd32(OUT + 0x10) == (cosm ? 11u : 9u) && c.rd32(OUT + 0x24) == (cosm ? 12u : 10u)
                     && c.rd32(OUT + 0x18) == (cosm ? 4u : 3u) && c.rd32(OUT + 0x2c) == (cosm ? 4u : 3u);
        if (!ok && kb++ < 5)
            std::printf("  comb converter: fw tone %.9g %.9g %.9g det %.9g %.9g %.9g, port %.9g %.9g %.9g %.9g %.9g %.9g\n", f32(OUT + 8), f32(OUT + 0xc),
                        f32(OUT + 0x14), f32(OUT + 0x1c), f32(OUT + 0x20), f32(OUT + 0x28), b.tone, b.toneEnv, b.toneLfo, b.detune, b.detuneEnv, b.detuneLfo);
    }
    std::printf("comb converter: %ld cases, %ld different\n", kn, kb);
    return counted(kb);
}

// … the note-on itself (0x894edf70; the buffer pool's slot finder
// 0x894ec2b0 hooked to hand out four buffers, which the allocator clears),
// the update with a moving pitch (0x894ee6a0), new blocks while the note
// sounds (0x894ed390) and the filter (0x894fa8d0), its buffer compared
// (the buffers: CB, XtCosmCheck.h; the hook stands from here on, for the later types as well)
void XtCosmCheck::writeComb(const XtCombBlock& b) {
    c.wr32(BLK, 9); c.wr32(BLK + 4, 0); c.wr8(BLK + 4, (uint8_t)b.octave); wf(BLK + 8, b.tone); wf(BLK + 0xc, b.toneEnv); c.wr32(BLK + 0x10, 9);
    wf(BLK + 0x14, b.toneLfo); c.wr32(BLK + 0x18, 3); wf(BLK + 0x1c, b.detune); wf(BLK + 0x20, b.detuneEnv); c.wr32(BLK + 0x24, 10);
    wf(BLK + 0x28, b.detuneLfo); c.wr32(BLK + 0x2c, 3);
}

bool XtCosmCheck::combSame(const XtCosmComb& port) {
    return same(f32(D + 0xbc), port.delay()) && same(f32(D + 0xc0), port.tone()) && same(f32(OBJ + 0x100), port.toneTarget())
        && same(f32(OBJ + 0x130), port.newDelay()) && same(f32(OBJ + 0x134), port.fraction()) && same(f32(OBJ + 0x138), port.newFraction())
        && same(f32(OBJ + 0x13c), port.progress()) && same(f32(D + 0x34), port.dc()) && (int)c.rd32(D + 4) == port.writeIndex();
}

// A note's pitch ratio: 1, near 1, far below or far above (main's pitchOf, its ranges as a table)
float XtCosmCheck::pitchOf() {
    static constexpr float kFrom[4] = { 1.0f, 0.5f, 0.03f, 2.0f };
    static constexpr float kTo[4] = { 1.0f, 2.0f, 0.2f, 32.0f };
    const int r = (int)(rnd() % 4);
    return r == 0 ? 1.0f : frnd(kFrom[r], kTo[r]);
}

int XtCosmCheck::combNotes() {
    c.hook(0x894ec2b0, [&](Sh4& m) { for (uint32_t i = 0; i < 4; ++i) m.wr32(m.r[5] + 4 * i, CB[i]); m.ret(0); });
    long mb = 0, mn = 0, qb = 0, qn = 0;
    for (int g = 0; g < nCases; ++g) {
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200); c.write(BLK, z.data(), 0x80);
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        for (uint32_t bI = 0; bI < 4; ++bI)
            for (uint32_t i = 0; i < 3267; ++i) wf(CB[bI] + 4 * i, frnd(-1, 1));    // the last note's junk
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // slot 1 Detune's, slot 2 Tone's
        float pitch = pitchOf();
        const float root = xtCosmRootHz((int)(rnd() % 128), (rnd() % 4) == 0);
        wf(OBJ, pitch); wf(OBJ + 4, root);
        wf(OBJ + 0x13c, (rnd() & 1) ? 0.0f : 1.5f);                              // the last note's crossfade
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtCombBlock b = xtCombBlock(combParams(), bva, bvb);
        writeComb(b);
        const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1);
        float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = l1, ol2 = l2;
        const float r1 = frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2); wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2);
        wf(EQ + 0x54, r1); wf(EC + 0x54, r2);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "comb note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmComb port;
        port.noteOn(b, pitch, root, e1S, o1, r1, l1, e2S, o2, r2, l2);
        ++mn;
        bool ok0 = combSame(port);
        for (uint32_t i = 0; i < 3267; ++i) ok0 = ok0 && f32(CB[0] + 4 * i) == 0.0f;
        if (!ok0 && mb++ < 5)
            std::printf("  comb note-on %d: fw delay %.9g tone %.9g t %.9g new %.9g frac %.9g p %.9g w %d, port %.9g %.9g %.9g %.9g %.9g %.9g %d\n", g,
                        f32(D + 0xbc), f32(D + 0xc0), f32(OBJ + 0x100), f32(OBJ + 0x130), f32(OBJ + 0x134), f32(OBJ + 0x13c), (int)c.rd32(D + 4),
                        port.delay(), port.tone(), port.toneTarget(), port.newDelay(), port.fraction(), port.progress(), port.writeIndex());
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13 || blkN % 14 == 3) {                  // updates, the pitch moving
                if (rnd() % 3) pitch = (rnd() & 1) ? pitchOf() : mul(pitch, frnd(0.98f, 1.02f));
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                const float nr1 = frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                uint32_t pb; std::memcpy(&pb, &pitch, 4);
                c.fb[0][4] = pb;                                       // the voice's pitch ratio (+0x144) in fr4
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "comb update: %s\n", c.error().c_str()); return 1; }
                port.update(pitch, o1, nr1, ol1, o2, nr2, ol2);
                ++mn;
                if (!combSame(port) && mb++ < 5)
                    std::printf("  comb update %d.%d: fw t %.9g new %.9g nfrac %.9g p %.9g, port %.9g %.9g %.9g %.9g\n", g, blkN, f32(OBJ + 0x100),
                                f32(OBJ + 0x130), f32(OBJ + 0x138), f32(OBJ + 0x13c), port.toneTarget(), port.newDelay(), port.newFraction(), port.progress());
            } else if (blkN % 14 == 8 && (rnd() & 1)) {               // a parameter change while the note sounds
                const XtCombBlock nb = xtCombBlock(combParams(), bva, bvb);
                writeComb(nb);
                if (!c.call(0x894ed390, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "comb block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb, o1, ol1, o2, ol2);
                ++mn;
                if (!combSame(port) && mb++ < 5)
                    std::printf("  comb block %d.%d: fw t %.9g new %.9g p %.9g, port %.9g %.9g %.9g\n", g, blkN, f32(OBJ + 0x100), f32(OBJ + 0x130),
                                f32(OBJ + 0x13c), port.toneTarget(), port.newDelay(), port.progress());
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x894fa8d0, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "comb filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++qn;
            bool ok = combSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            for (uint32_t i = 0; i < 3267; ++i) ok = ok && same(f32(CB[0] + 4 * i), port.buffer()[i]);
            if (!ok && qb++ < 6)
                std::printf("  comb filter %d block %d: fw out %.9g %.9g delay %.9g tone %.9g p %.9g dc %.9g, port %.9g %.9g %.9g %.9g %.9g %.9g\n", g, blkN,
                            f32(BUF), f32(BUF + 248), f32(D + 0xbc), f32(D + 0xc0), f32(OBJ + 0x13c), f32(D + 0x34), lr[0], lr[62], port.delay(),
                            port.tone(), port.progress(), port.dc());
        }
    }
    std::printf("comb note-on, block and update: %ld cases, %ld different\n", mn, mb);
    std::printf("comb filter: %ld blocks of 32 frames, %ld different\n", qn, qb);
    return counted(mb + qb);
}

// The Resonator (block code 6): the firmware's expf (0x8952f6f4) on its
// range here (±1.6) and on random bit patterns, the converter
// (0x894dcf00), then the note-on, updates, new blocks (0x894ed0a0) and
// the filter (0x894ffa10)
int XtCosmCheck::fwExpf() {
    long eb = 0, en = 0;
    for (int k = 0; k < 400000; ++k) {
        float x;
        if (k & 1) { const uint32_t u = (uint32_t)rnd() << 16 | (uint32_t)rnd(); std::memcpy(&x, &u, 4); }
        else x = frnd(-1.6f, 1.6f);
        uint32_t u;
        std::memcpy(&u, &x, 4); c.fb[0][4] = u;
        if (!c.call(0x8952f6f4, {}, sp)) { std::fprintf(stderr, "expf: %s\n", c.error().c_str()); return 1; }
        float fw;
        std::memcpy(&fw, &c.fb[0][0], 4);
        const float pt = xtCosmExpf(x);
        ++en;
        if (!same(fw, pt) && eb++ < 5) std::printf("  expf(%.9g = %08x): fw %.9g port %.9g\n", x, u, fw, pt);
    }
    std::printf("expf: %ld cases, %ld different\n", en, eb);
    return counted(eb);
}

XtResParams XtCosmCheck::resParams() {
    XtResParams p;
    p.type = (int)(rnd() % 3); p.size = (int)(rnd() % 128); p.sizeKf = (int)(rnd() % 41) - 20; p.sizeLfo = (int)(rnd() % 127) - 63;
    p.sizeEnv = (int)(rnd() % 127) - 63; p.balance = (int)(rnd() % 101); p.balanceLfo = (int)(rnd() % 127) - 63;
    p.balanceEnv = (int)(rnd() % 127) - 63;
    return p;
}

void XtCosmCheck::writeRes(const XtResBlock& b, int cosm) {
    std::vector<uint8_t> z(0x30, 0);
    c.write(BLK, z.data(), 0x30);
    c.wr32(BLK, 6); c.wr8(BLK + 4, (uint8_t)b.type); wf(BLK + 8, b.size); wf(BLK + 0xc, b.sizeEnv); c.wr32(BLK + 0x10, cosm ? 11 : 9);
    wf(BLK + 0x14, b.sizeLfo); c.wr32(BLK + 0x18, cosm ? 4 : 3); wf(BLK + 0x1c, b.balance); wf(BLK + 0x20, b.balanceEnv);
    c.wr32(BLK + 0x24, cosm ? 12 : 10); wf(BLK + 0x28, b.balanceLfo); c.wr32(BLK + 0x2c, cosm ? 4 : 3);
}

int XtCosmCheck::resConverter() {
    long rb = 0, rn = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtResParams p = resParams();
        const int cosm = (int)(rnd() & 1), key = (int)(rnd() % 128);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int vals[8] = { p.type, p.size, p.sizeKf, p.sizeLfo, p.sizeEnv, p.balance, p.balanceLfo, p.balanceEnv };
        for (int i = 0; i < 8; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894dcf00, { IN, OUT }, sp)) { std::fprintf(stderr, "res converter: %s\n", c.error().c_str()); return 1; }
        writeRes(xtResBlock(p, key, va, vb), cosm);
        ++rn;
        std::vector<uint8_t> fw(0x30), pt(0x30);
        c.read(OUT, fw.data(), 0x30); c.read(BLK, pt.data(), 0x30);
        if (fw != pt && rb++ < 5) {
            std::printf("  res converter key %d:", key);
            for (uint32_t i = 0; i < 0x30; i += 4)
                if (c.rd32(OUT + i) != c.rd32(BLK + i)) std::printf(" +%02x fw %08x port %08x", i, c.rd32(OUT + i), c.rd32(BLK + i));
            std::printf("\n");
        }
    }
    std::printf("res converter: %ld cases, %ld different\n", rn, rb);
    return counted(rb);
}

bool XtCosmCheck::resSame(const XtCosmRes& port) {
    bool ok = same(f32(D + 0xbc), port.size()) && same(f32(D + 0xc0), port.balance()) && same(f32(D + 0xa4), port.sizeTarget())
           && same(f32(D + 0xa8), port.balanceTarget());
    for (uint32_t i = 0; i < 12; ++i) ok = ok && same(f32(D + 0x1c + 4 * i), port.state()[i]);
    return ok;
}

int XtCosmCheck::resNotes() {
    long ab = 0, an = 0, gb = 0, gn = 0;
    for (int g = 0; g < nCases; ++g) {
        const int cosm = (int)(rnd() & 1);
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // slot 1 Size's, slot 2 Balance's
        const int key = (int)(rnd() % 128);
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtResBlock b = xtResBlock(resParams(), key, bva, bvb);
        writeRes(b, cosm);
        const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1);
        float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = l1, ol2 = l2;
        const float r1 = frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2); wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2);
        wf(EQ + 0x54, r1); wf(EC + 0x54, r2);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "res note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmRes port;
        port.noteOn(b, e1S, o1, r1, l1, e2S, o2, r2, l2);
        ++an;
        if (!resSame(port) && ab++ < 5)
            std::printf("  res note-on %d: fw size %.9g bal %.9g t %.9g %.9g, port %.9g %.9g %.9g %.9g\n", g, f32(D + 0xbc), f32(D + 0xc0),
                        f32(D + 0xa4), f32(D + 0xa8), port.size(), port.balance(), port.sizeTarget(), port.balanceTarget());
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13 || blkN % 14 == 3) {                  // updates
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                const float nr1 = frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                c.fb[0][4] = 0x3f800000;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "res update: %s\n", c.error().c_str()); return 1; }
                port.update(o1, nr1, ol1, o2, nr2, ol2);
                ++an;
                if (!resSame(port) && ab++ < 5)
                    std::printf("  res update %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.sizeTarget(),
                                port.balanceTarget());
            } else if (blkN % 14 == 8 && (rnd() & 1)) {               // a parameter change while the note sounds
                const XtResBlock nb2 = xtResBlock(resParams(), key, bva, bvb);
                writeRes(nb2, cosm);
                if (!c.call(0x894ed0a0, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "res block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb2, o1, ol1, o2, ol2);
                ++an;
                if (!resSame(port) && ab++ < 5)
                    std::printf("  res block %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.sizeTarget(),
                                port.balanceTarget());
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x894ffa10, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "res filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++gn;
            bool ok = resSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            if (!ok && gb++ < 6)
                std::printf("  res filter %d block %d: fw out %.9g %.9g size %.9g bal %.9g a0 %.9g, port %.9g %.9g %.9g %.9g %.9g\n", g, blkN,
                            f32(BUF), f32(BUF + 248), f32(D + 0xbc), f32(D + 0xc0), f32(D + 0x1c), lr[0], lr[62], port.size(), port.balance(),
                            port.state()[0]);
        }
    }
    std::printf("res note-on, block and update: %ld cases, %ld different\n", an, ab);
    std::printf("res filter: %ld blocks of 32 frames, %ld different\n", gn, gb);
    return counted(ab + gb);
}
#endif
