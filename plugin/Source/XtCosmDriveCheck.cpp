// xt_cosm's check of Wave Shape and OD/Dist (XtCosmCheck.h; out of XtCosm.cpp in v675).
#ifdef XT_COSM_MAIN
#include "XtCosmCheck.h"
#include <cstdio>
#include <vector>

using namespace xtcosmrig;

// Wave Shape (block code 3): the converter (0x894dcbf0), then the
// note-on, updates, new blocks (0x894ecee0) and the filter (0x89503ef0,
// types 0…2 by 0x89503980, 3…5 by 0x89503c40)
XtWsParams XtCosmCheck::wsParams() {
    XtWsParams p;
    p.type = (int)(rnd() % 6); p.level = (int)(rnd() % 128); p.drive = (int)(rnd() % 128); p.driveEnv = (int)(rnd() % 127) - 63;
    p.driveLfo = (int)(rnd() % 127) - 63; p.tone = (int)(rnd() % 128); p.toneKf = (int)(rnd() % 41) - 20;
    p.toneLfo = (int)(rnd() % 127) - 63; p.toneEnv = (int)(rnd() % 127) - 63;
    return p;
}

void XtCosmCheck::writeWs(const XtWsBlock& b, int cosm) {
    std::vector<uint8_t> z(0x34, 0);
    c.write(BLK, z.data(), 0x34);
    c.wr32(BLK, 3); c.wr8(BLK + 4, (uint8_t)b.type); wf(BLK + 8, b.drive); wf(BLK + 0xc, b.driveEnv); c.wr32(BLK + 0x10, cosm ? 11 : 9);
    wf(BLK + 0x14, b.driveLfo); c.wr32(BLK + 0x18, cosm ? 4 : 3); wf(BLK + 0x1c, b.tone); wf(BLK + 0x20, b.toneEnv);
    c.wr32(BLK + 0x24, cosm ? 12 : 10); wf(BLK + 0x28, b.toneLfo); c.wr32(BLK + 0x2c, cosm ? 4 : 3); wf(BLK + 0x30, b.level);
}

int XtCosmCheck::wsConverter() {
    long wb3 = 0, wn3 = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtWsParams p = wsParams();
        const int cosm = (int)(rnd() & 1), key = (int)(rnd() % 128);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int vals[9] = { p.type, p.level, p.drive, p.driveEnv, p.driveLfo, p.tone, p.toneKf, p.toneLfo, p.toneEnv };
        for (int i = 0; i < 9; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894dcbf0, { IN, OUT }, sp)) { std::fprintf(stderr, "ws converter: %s\n", c.error().c_str()); return 1; }
        writeWs(xtWsBlock(p, key, va, vb), cosm);
        ++wn3;
        std::vector<uint8_t> fw(0x34), pt(0x34);
        c.read(OUT, fw.data(), 0x34); c.read(BLK, pt.data(), 0x34);
        if (fw != pt && wb3++ < 5) {
            std::printf("  ws converter key %d:", key);
            for (uint32_t i = 0; i < 0x34; i += 4)
                if (c.rd32(OUT + i) != c.rd32(BLK + i)) std::printf(" +%02x fw %08x port %08x", i, c.rd32(OUT + i), c.rd32(BLK + i));
            std::printf("\n");
        }
    }
    std::printf("ws converter: %ld cases, %ld different\n", wn3, wb3);
    return counted(wb3);
}

bool XtCosmCheck::wsSame(const XtCosmWs& port) {
    bool ok = same(f32(D + 0xbc), port.drive()) && same(f32(D + 0xc0), port.tone()) && same(f32(D + 0xa4), port.driveTarget())
           && same(f32(D + 0xa8), port.toneTarget()) && same(f32(D + 0x8c), port.gain());
    for (uint32_t i = 0; i < 6; ++i) ok = ok && same(f32(D + 0x1c + 4 * i), port.state()[i]);
    return ok;
}

int XtCosmCheck::wsNotes() {
    long xb3 = 0, xn3 = 0, yb3 = 0, yn3 = 0;
    for (int g = 0; g < nCases; ++g) {
        const int cosm = (int)(rnd() & 1);
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // slot 1 Drive's, slot 2 Tone's
        const int key = (int)(rnd() % 128);
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtWsBlock b = xtWsBlock(wsParams(), key, bva, bvb);
        writeWs(b, cosm);
        const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1);
        float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = l1, ol2 = l2;
        const float r1 = frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2); wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2);
        wf(EQ + 0x54, r1); wf(EC + 0x54, r2);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "ws note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmWs port;
        port.noteOn(b, e1S, o1, r1, l1, e2S, o2, r2, l2);
        ++xn3;
        if (!wsSame(port) && xb3++ < 5)
            std::printf("  ws note-on %d: fw drive %.9g tone %.9g t %.9g %.9g gain %.9g, port %.9g %.9g %.9g %.9g %.9g\n", g, f32(D + 0xbc),
                        f32(D + 0xc0), f32(D + 0xa4), f32(D + 0xa8), f32(D + 0x8c), port.drive(), port.tone(), port.driveTarget(),
                        port.toneTarget(), port.gain());
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13 || blkN % 14 == 3) {                  // updates
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                const float nr1 = frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                c.fb[0][4] = 0x3f800000;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "ws update: %s\n", c.error().c_str()); return 1; }
                port.update(o1, nr1, ol1, o2, nr2, ol2);
                ++xn3;
                if (!wsSame(port) && xb3++ < 5)
                    std::printf("  ws update %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.driveTarget(),
                                port.toneTarget());
            } else if (blkN % 14 == 8 && (rnd() & 1)) {               // a parameter change while the note sounds
                const XtWsBlock nb3 = xtWsBlock(wsParams(), key, bva, bvb);
                writeWs(nb3, cosm);
                if (!c.call(0x894ecee0, { OBJ, BLK + 4 }, sp)) { std::fprintf(stderr, "ws block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb3, o1, ol1, o2, ol2);
                ++xn3;
                if (!wsSame(port) && xb3++ < 5)
                    std::printf("  ws block %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.driveTarget(),
                                port.toneTarget());
            }
            float lr[64];
            const int ar = (int)(rnd() % 5);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e8f : ar == 2 ? 2.2e8f : ar == 3 ? 1.0e9f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x89503ef0, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "ws filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++yn3;
            bool ok = wsSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            if (!ok && yb3++ < 6)
                std::printf("  ws filter %d block %d type %d: fw out %.9g %.9g drive %.9g tone %.9g, port %.9g %.9g %.9g %.9g\n", g, blkN,
                            c.rd8(OBJ + 0x14), f32(BUF), f32(BUF + 248), f32(D + 0xbc), f32(D + 0xc0), lr[0], lr[62], port.drive(), port.tone());
        }
    }
    std::printf("ws note-on, block and update: %ld cases, %ld different\n", xn3, xb3);
    std::printf("ws filter: %ld blocks of 32 frames, %ld different\n", yn3, yb3);
    return counted(xb3 + yb3);
}

// OD/Dist (block codes 1 OD, 2 DS): the converter (0x894dc8b0), then the
// note-on, updates, new blocks (0x894ee4a0, some of the other code) and
// the filters (0x894fef70, 0x894fc570)
XtOdParams XtCosmCheck::odParams() {
    XtOdParams p;
    p.type = (int)(rnd() & 1); p.level = (int)(rnd() % 128); p.drive = (int)(rnd() % 128); p.driveLfo = (int)(rnd() % 127) - 63;
    p.driveEnv = (int)(rnd() % 127) - 63; p.tone = (int)(rnd() % 128); p.toneKf = (int)(rnd() % 41) - 20;
    p.toneLfo = (int)(rnd() % 127) - 63; p.toneEnv = (int)(rnd() % 127) - 63;
    return p;
}

void XtCosmCheck::writeOd(const XtOdBlock& b, int cosm) {
    std::vector<uint8_t> z(0x30, 0);
    c.write(BLK, z.data(), 0x30);
    c.wr32(BLK, b.ds ? 2 : 1); wf(BLK + 4, b.drive); wf(BLK + 8, b.driveEnv); c.wr32(BLK + 0xc, cosm ? 11 : 9); wf(BLK + 0x10, b.driveLfo);
    c.wr32(BLK + 0x14, cosm ? 4 : 3); wf(BLK + 0x18, b.tone); wf(BLK + 0x1c, b.toneEnv); c.wr32(BLK + 0x20, cosm ? 12 : 10);
    wf(BLK + 0x24, b.toneLfo); c.wr32(BLK + 0x28, cosm ? 4 : 3); wf(BLK + 0x2c, b.level);
}

int XtCosmCheck::odConverter() {
    long ub3 = 0, un3 = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtOdParams p = odParams();
        const int cosm = (int)(rnd() & 1), key = (int)(rnd() % 128);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int vals[9] = { p.type, p.level, p.drive, p.driveLfo, p.driveEnv, p.tone, p.toneKf, p.toneLfo, p.toneEnv };
        for (int i = 0; i < 9; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894dc8b0, { IN, OUT }, sp)) { std::fprintf(stderr, "od converter: %s\n", c.error().c_str()); return 1; }
        writeOd(xtOdBlock(p, key, va, vb), cosm);
        ++un3;
        std::vector<uint8_t> fw(0x30), pt(0x30);
        c.read(OUT, fw.data(), 0x30); c.read(BLK, pt.data(), 0x30);
        if (fw != pt && ub3++ < 5) {
            std::printf("  od converter key %d:", key);
            for (uint32_t i = 0; i < 0x30; i += 4)
                if (c.rd32(OUT + i) != c.rd32(BLK + i)) std::printf(" +%02x fw %08x port %08x", i, c.rd32(OUT + i), c.rd32(BLK + i));
            std::printf("\n");
        }
    }
    std::printf("od converter: %ld cases, %ld different\n", un3, ub3);
    return counted(ub3);
}

bool XtCosmCheck::odSame(const XtCosmOd& port) {
    bool ok = same(f32(D + 0xbc), port.drive()) && same(f32(D + 0xc0), port.tone()) && same(f32(D + 0xa4), port.driveTarget())
           && same(f32(D + 0xa8), port.toneTarget()) && same(f32(D + 0x8c), port.gain());
    for (uint32_t i = 0; i < 9; ++i) ok = ok && same(f32(D + 0x1c + 4 * i), port.state()[i]);
    return ok;
}

int XtCosmCheck::odNotes() {
    long vb3 = 0, vn3 = 0, tb3 = 0, tn3 = 0;
    for (int g = 0; g < nCases; ++g) {
        const int cosm = (int)(rnd() & 1);
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // slot 1 Drive's, slot 2 Tone's
        const int key = (int)(rnd() % 128);
        const float bva = frnd(0, 1), bvb = frnd(0, 1);
        const XtOdBlock b = xtOdBlock(odParams(), key, bva, bvb);
        writeOd(b, cosm);
        const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1);
        float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = l1, ol2 = l2;
        const float r1 = frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2); wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2);
        wf(EQ + 0x54, r1); wf(EC + 0x54, r2);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "od note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmOd port;
        port.noteOn(b, e1S, o1, r1, l1, e2S, o2, r2, l2);
        ++vn3;
        if (!odSame(port) && vb3++ < 5)
            std::printf("  od note-on %d: fw drive %.9g tone %.9g t %.9g %.9g gain %.9g, port %.9g %.9g %.9g %.9g %.9g\n", g, f32(D + 0xbc),
                        f32(D + 0xc0), f32(D + 0xa4), f32(D + 0xa8), f32(D + 0x8c), port.drive(), port.tone(), port.driveTarget(),
                        port.toneTarget(), port.gain());
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13 || blkN % 14 == 3) {                  // updates
                o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                const float nr1 = frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                c.fb[0][4] = 0x3f800000;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "od update: %s\n", c.error().c_str()); return 1; }
                port.update(o1, nr1, ol1, o2, nr2, ol2);
                ++vn3;
                if (!odSame(port) && vb3++ < 5)
                    std::printf("  od update %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.driveTarget(),
                                port.toneTarget());
            } else if (blkN % 7 == 1 && (rnd() & 1)) {                // a parameter change while the note sounds, some of the other code
                XtOdParams np = odParams();
                if (rnd() % 4) np.type = b.ds ? 1 : 0;
                const XtOdBlock nb3 = xtOdBlock(np, key, bva, bvb);
                writeOd(nb3, cosm);
                if (!c.call(0x894ee4a0, { OBJ, BLK }, sp)) { std::fprintf(stderr, "od block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb3, o1, ol1, o2, ol2);
                ++vn3;
                if (!odSame(port) && vb3++ < 5)
                    std::printf("  od block %d.%d: fw t %.9g %.9g, port %.9g %.9g\n", g, blkN, f32(D + 0xa4), f32(D + 0xa8), port.driveTarget(),
                                port.toneTarget());
            }
            float lr[64];
            const int ar = (int)(rnd() % 6);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 3.0e7f : ar == 2 ? 2.0e8f : ar == 3 ? 1.0e9f : ar == 4 ? 2.1e9f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(b.ds ? 0x894fc570 : 0x894fef70, { D, OBJ + 0x10, OBJ, BUF }, sp)) {
                std::fprintf(stderr, "od filter: %s\n", c.error().c_str());
                return 1;
            }
            port.process(lr);
            ++tn3;
            bool ok = odSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            if (!ok && tb3++ < 6)
                std::printf("  od filter %d block %d %s: fw out %.9g %.9g drive %.9g tone %.9g, port %.9g %.9g %.9g %.9g\n", g, blkN,
                            b.ds ? "DS" : "OD", f32(BUF), f32(BUF + 248), f32(D + 0xbc), f32(D + 0xc0), lr[0], lr[62], port.drive(), port.tone());
        }
    }
    std::printf("od note-on, block and update: %ld cases, %ld different\n", vn3, vb3);
    std::printf("od filter: %ld blocks of 32 frames, %ld different\n", tn3, tb3);
    return counted(vb3 + tb3);
}
#endif
