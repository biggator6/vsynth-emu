// xt_cosm's check of the Frequency Shifter and Lo-Fi (XtCosmCheck.h; out of XtCosm.cpp in v675).
#ifdef XT_COSM_MAIN
#include "XtCosmCheck.h"
#include <cstdio>
#include <vector>

using namespace xtcosmrig;

// The Frequency Shifter (block code 18): the converter (0x894ddde0), then
// the note-on, updates, new blocks (0x894edc80) and the filter
// (0x894fda60), its ring buffer compared
XtFsParams XtCosmCheck::fsParams() {
    XtFsParams p;
    p.depth = (int)(rnd() % 128); p.depthKf = (int)(rnd() % 41) - 20; p.depthLfo = (int)(rnd() % 127) - 63;
    p.depthEnv = (int)(rnd() % 127) - 63; p.balance = (int)(rnd() % 101); p.balanceLfo = (int)(rnd() % 127) - 63;
    p.balanceEnv = (int)(rnd() % 127) - 63;
    return p;
}

void XtCosmCheck::writeFs(const XtFsBlock& b, int cosm) {
    std::vector<uint8_t> z(0x2c, 0);
    c.write(BLK, z.data(), 0x2c);
    c.wr32(BLK, 18); wf(BLK + 4, b.depth); wf(BLK + 8, b.depthEnv); c.wr32(BLK + 0xc, cosm ? 11 : 9); wf(BLK + 0x10, b.depthLfo);
    c.wr32(BLK + 0x14, cosm ? 4 : 3); wf(BLK + 0x18, b.balance); wf(BLK + 0x1c, b.balanceEnv); c.wr32(BLK + 0x20, cosm ? 12 : 10);
    wf(BLK + 0x24, b.balanceLfo); c.wr32(BLK + 0x28, cosm ? 4 : 3);
}

int XtCosmCheck::fsConverter() {
    long hb = 0, hn = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtFsParams p = fsParams();
        const int cosm = (int)(rnd() & 1), key = (int)(rnd() % 128);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int vals[7] = { p.depth, p.depthKf, p.depthLfo, p.depthEnv, p.balance, p.balanceLfo, p.balanceEnv };
        for (int i = 0; i < 7; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894ddde0, { IN, OUT }, sp)) { std::fprintf(stderr, "fs converter: %s\n", c.error().c_str()); return 1; }
        writeFs(xtFsBlock(p, key, va, vb), cosm);
        ++hn;
        std::vector<uint8_t> fw(0x2c), pt(0x2c);
        c.read(OUT, fw.data(), 0x2c); c.read(BLK, pt.data(), 0x2c);
        if (fw != pt && hb++ < 5) {
            std::printf("  fs converter key %d:", key);
            for (uint32_t i = 0; i < 0x2c; i += 4)
                if (c.rd32(OUT + i) != c.rd32(BLK + i)) std::printf(" +%02x fw %08x port %08x", i, c.rd32(OUT + i), c.rd32(BLK + i));
            std::printf("\n");
        }
    }
    std::printf("fs converter: %ld cases, %ld different\n", hn, hb);
    return counted(hb);
}

bool XtCosmCheck::fsSame(const XtCosmFs& port) {
    return same(f32(D + 0xbc), port.depth()) && same(f32(D + 0xc0), port.balance()) && same(f32(D + 0xa4), port.depthTarget())
        && same(f32(D + 0xa8), port.balanceTarget()) && same(f32(D + 0x94), port.phase()) && (int)c.rd32(D + 4) == port.writeIndex();
}

int XtCosmCheck::fsNotes() {
    long vb2 = 0, vn = 0, wb = 0, wn = 0;
    for (int g = 0; g < nCases; ++g) {
        const int cosm = (int)(rnd() & 1);
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        for (uint32_t bI = 0; bI < 4; ++bI)
            for (uint32_t i = 0; i < 3267; ++i) wf(CB[bI] + 4 * i, frnd(-1, 1));                    // the last note's junk
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // slot 1 Depth's, slot 2 Balance's
        const int key = (int)(rnd() % 128);
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtFsBlock b = xtFsBlock(fsParams(), key, bva, bvb);
        writeFs(b, cosm);
        const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1);
        float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = l1, ol2 = l2;
        const float r1 = frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2); wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2);
        wf(EQ + 0x54, r1); wf(EC + 0x54, r2);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "fs note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmFs port;
        port.noteOn(b, e1S, o1, r1, l1, e2S, o2, r2, l2);
        ++vn;
        bool ok0 = fsSame(port);
        for (uint32_t i = 0; i < 3266; ++i) ok0 = ok0 && f32(CB[0] + 4 * i) == 0.0f;
        if (!ok0 && vb2++ < 5)
            std::printf("  fs note-on %d: fw depth %.9g bal %.9g t %.9g %.9g ph %.9g w %d, port %.9g %.9g %.9g %.9g %.9g %d\n", g, f32(D + 0xbc),
                        f32(D + 0xc0), f32(D + 0xa4), f32(D + 0xa8), f32(D + 0x94), (int)c.rd32(D + 4), port.depth(), port.balance(),
                        port.depthTarget(), port.balanceTarget(), port.phase(), port.writeIndex());
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13 || blkN % 14 == 3) {                  // updates
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                const float nr1 = frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                c.fb[0][4] = 0x3f800000;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "fs update: %s\n", c.error().c_str()); return 1; }
                port.update(o1, nr1, ol1, o2, nr2, ol2);
                ++vn;
                if (!fsSame(port) && vb2++ < 5)
                    std::printf("  fs update %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.depthTarget(),
                                port.balanceTarget());
            } else if (blkN % 14 == 8 && (rnd() & 1)) {               // a parameter change while the note sounds
                const XtFsBlock nb2 = xtFsBlock(fsParams(), key, bva, bvb);
                writeFs(nb2, cosm);
                if (!c.call(0x894edc80, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "fs block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb2, o1, ol1, o2, ol2);
                ++vn;
                if (!fsSame(port) && vb2++ < 5)
                    std::printf("  fs block %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.depthTarget(),
                                port.balanceTarget());
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x894fda60, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "fs filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++wn;
            bool ok = fsSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            for (uint32_t i = 0; i < 3266; ++i) ok = ok && same(f32(CB[0] + 4 * i), port.buffer()[i]);
            if (!ok && wb++ < 6)
                std::printf("  fs filter %d block %d: fw out %.9g %.9g depth %.9g ph %.9g, port %.9g %.9g %.9g %.9g\n", g, blkN, f32(BUF),
                            f32(BUF + 248), f32(D + 0xbc), f32(D + 0x94), lr[0], lr[62], port.depth(), port.phase());
        }
    }
    std::printf("fs note-on, block and update: %ld cases, %ld different\n", vn, vb2);
    std::printf("fs filter: %ld blocks of 32 frames, %ld different\n", wn, wb);
    return counted(vb2 + wb);
}

// Lo-Fi (block code 19): the converter (0x894ddf80), then the note-on,
// updates, new blocks (0x894edd60) and the filter (0x894fe9c0)
XtLofiParams XtCosmCheck::lofiParams() {
    XtLofiParams p;
    p.bitDown = (int)(rnd() % 16); p.rateDown = (int)(rnd() % 6); p.filter = (int)(rnd() % 128); p.filterKf = (int)(rnd() % 41) - 20;
    p.filterLfo = (int)(rnd() % 127) - 63; p.filterEnv = (int)(rnd() % 127) - 63; p.balance = (int)(rnd() % 101);
    p.balanceLfo = (int)(rnd() % 127) - 63; p.balanceEnv = (int)(rnd() % 127) - 63;
    return p;
}

void XtCosmCheck::writeLofi(const XtLofiBlock& b, int cosm) {
    std::vector<uint8_t> z(0x30, 0);
    c.write(BLK, z.data(), 0x30);
    c.wr32(BLK, 19); c.wr8(BLK + 4, (uint8_t)b.bitDown); c.wr8(BLK + 5, (uint8_t)b.rateDown); wf(BLK + 8, b.filter);
    wf(BLK + 0xc, b.filterEnv); c.wr32(BLK + 0x10, cosm ? 11 : 9); wf(BLK + 0x14, b.filterLfo); c.wr32(BLK + 0x18, cosm ? 4 : 3);
    wf(BLK + 0x1c, b.balance); wf(BLK + 0x20, b.balanceEnv); c.wr32(BLK + 0x24, cosm ? 12 : 10); wf(BLK + 0x28, b.balanceLfo);
    c.wr32(BLK + 0x2c, cosm ? 4 : 3);
}

int XtCosmCheck::lofiConverter() {
    long ib = 0, in_ = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtLofiParams p = lofiParams();
        const int cosm = (int)(rnd() & 1), key = (int)(rnd() % 128);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int vals[9] = { p.bitDown, p.rateDown, p.filter, p.filterKf, p.filterLfo, p.filterEnv, p.balance, p.balanceLfo, p.balanceEnv };
        for (int i = 0; i < 9; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894ddf80, { IN, OUT }, sp)) { std::fprintf(stderr, "lofi converter: %s\n", c.error().c_str()); return 1; }
        writeLofi(xtLofiBlock(p, key, va, vb), cosm);
        ++in_;
        std::vector<uint8_t> fw(0x30), pt(0x30);
        c.read(OUT, fw.data(), 0x30); c.read(BLK, pt.data(), 0x30);
        if (fw != pt && ib++ < 5) {
            std::printf("  lofi converter key %d:", key);
            for (uint32_t i = 0; i < 0x30; i += 4)
                if (c.rd32(OUT + i) != c.rd32(BLK + i)) std::printf(" +%02x fw %08x port %08x", i, c.rd32(OUT + i), c.rd32(BLK + i));
            std::printf("\n");
        }
    }
    std::printf("lofi converter: %ld cases, %ld different\n", in_, ib);
    return counted(ib);
}

bool XtCosmCheck::lofiSame(const XtCosmLofi& port) {
    bool ok = same(f32(D + 0xbc), port.filter()) && same(f32(D + 0xc0), port.balance()) && same(f32(D + 0xa4), port.filterTarget())
           && same(f32(D + 0xa8), port.balanceTarget());
    for (uint32_t i = 0; i < 6; ++i) ok = ok && same(f32(D + 0x1c + 4 * i), port.state()[i]);
    return ok;
}

int XtCosmCheck::lofiNotes() {
    long jb = 0, jn = 0, lb = 0, ln = 0;
    for (int g = 0; g < nCases; ++g) {
        const int cosm = (int)(rnd() & 1);
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // slot 1 Filter's, slot 2 Balance's
        const int key = (int)(rnd() % 128);
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtLofiBlock b = xtLofiBlock(lofiParams(), key, bva, bvb);
        writeLofi(b, cosm);
        const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1);
        float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = l1, ol2 = l2;
        const float r1 = frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2); wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2);
        wf(EQ + 0x54, r1); wf(EC + 0x54, r2);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "lofi note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmLofi port;
        port.noteOn(b, e1S, o1, r1, l1, e2S, o2, r2, l2);
        ++jn;
        if (!lofiSame(port) && jb++ < 5)
            std::printf("  lofi note-on %d: fw filter %.9g bal %.9g t %.9g %.9g, port %.9g %.9g %.9g %.9g\n", g, f32(D + 0xbc), f32(D + 0xc0),
                        f32(D + 0xa4), f32(D + 0xa8), port.filter(), port.balance(), port.filterTarget(), port.balanceTarget());
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13 || blkN % 14 == 3) {                  // updates
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                const float nr1 = frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                c.fb[0][4] = 0x3f800000;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "lofi update: %s\n", c.error().c_str()); return 1; }
                port.update(o1, nr1, ol1, o2, nr2, ol2);
                ++jn;
                if (!lofiSame(port) && jb++ < 5)
                    std::printf("  lofi update %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.filterTarget(),
                                port.balanceTarget());
            } else if (blkN % 14 == 8 && (rnd() & 1)) {               // a parameter change while the note sounds
                const XtLofiBlock nb2 = xtLofiBlock(lofiParams(), key, bva, bvb);
                writeLofi(nb2, cosm);
                if (!c.call(0x894edd60, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "lofi block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb2, o1, ol1, o2, ol2);
                ++jn;
                if (!lofiSame(port) && jb++ < 5)
                    std::printf("  lofi block %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.filterTarget(),
                                port.balanceTarget());
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x894fe9c0, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "lofi filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++ln;
            bool ok = lofiSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            if (!ok && lb++ < 6)
                std::printf("  lofi filter %d block %d: fw out %.9g %.9g filter %.9g bal %.9g b2 %.9g, port %.9g %.9g %.9g %.9g %.9g\n", g, blkN,
                            f32(BUF), f32(BUF + 248), f32(D + 0xbc), f32(D + 0xc0), f32(D + 0x28), lr[0], lr[62], port.filter(), port.balance(),
                            port.state()[3]);
        }
    }
    std::printf("lofi note-on, block and update: %ld cases, %ld different\n", jn, jb);
    std::printf("lofi filter: %ld blocks of 32 frames, %ld different\n", ln, lb);
    return counted(jb + lb);
}
#endif
