// xt_cosm's check of the Compressor and the Limiter (XtCosmCheck.h; out of XtCosm.cpp in v675).
#ifdef XT_COSM_MAIN
#include "XtCosmCheck.h"
#include <cstdio>
#include <vector>

using namespace xtcosmrig;

// The Compressor (block code 15): the converter (0x894ddc50), then the
// note-on, new blocks (0x894ee5c0) and the filter (0x894fab80), its ring
// compared
XtCompParams XtCosmCheck::compParams() {
    XtCompParams p;
    p.attack = (int)(rnd() % 128); p.sustain = (int)(rnd() % 128); p.level = (int)(rnd() % 128);
    return p;
}

void XtCosmCheck::writeComp(const XtCompBlock& b) {
    c.wr32(BLK, 15); wf(BLK + 4, b.attack); wf(BLK + 8, b.sustain); wf(BLK + 0xc, b.gain);
}

int XtCosmCheck::compConverter() {
    long kb2 = 0, kn2 = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtCompParams p = compParams();
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100); c.write(BLK, z.data(), 0x10);
        c.wr8(IN + 2, (uint8_t)(rnd() & 1)); c.wr8(IN + 3, (uint8_t)(rnd() % 128));
        c.wr16(IN + 0x12, (uint16_t)p.attack); c.wr16(IN + 0x14, (uint16_t)p.sustain); c.wr16(IN + 0x16, (uint16_t)p.level);
        if (!c.call(0x894ddc50, { IN, OUT }, sp)) { std::fprintf(stderr, "comp converter: %s\n", c.error().c_str()); return 1; }
        writeComp(xtCompBlock(p));
        ++kn2;
        std::vector<uint8_t> fw(0x10), pt(0x10);
        c.read(OUT, fw.data(), 0x10); c.read(BLK, pt.data(), 0x10);
        if (fw != pt && kb2++ < 5)
            std::printf("  comp converter %d %d %d: fw %08x %08x %08x port %08x %08x %08x\n", p.attack, p.sustain, p.level, c.rd32(OUT + 4),
                        c.rd32(OUT + 8), c.rd32(OUT + 0xc), c.rd32(BLK + 4), c.rd32(BLK + 8), c.rd32(BLK + 0xc));
    }
    std::printf("comp converter: %ld cases, %ld different\n", kn2, kb2);
    return counted(kb2);
}

bool XtCosmCheck::compSame(const XtCosmComp& port) {
    bool ok = same(f32(D + 0x98), port.gainTarget()) && same(f32(D + 0x9c), port.gain()) && same(f32(D + 0xa0), port.envelope())
           && (int)c.rd32(D + 4) == port.writeIndex();
    for (uint32_t i = 0; i < 3; ++i) ok = ok && same(f32(D + 0x8c + 4 * i), port.slews()[i]);
    return ok;
}

int XtCosmCheck::compNotes() {
    long ob2 = 0, on2 = 0, fb2 = 0, fn2 = 0;
    for (int g = 0; g < nCases; ++g) {
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t bI = 0; bI < 4; ++bI)
            for (uint32_t i = 0; i < 3267; ++i) wf(CB[bI] + 4 * i, frnd(-1, 1));                    // the last note's junk
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // read by the note-on, unused here
        c.write(BLK, z.data(), 0x10);
        const XtCompBlock b = xtCompBlock(compParams());
        writeComp(b);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "comp note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmComp port;
        port.noteOn(b);
        ++on2;
        bool ok0 = compSame(port);
        for (uint32_t i = 0; i < 3266; ++i) ok0 = ok0 && f32(CB[0] + 4 * i) == 0.0f;
        if (!ok0 && ob2++ < 5)
            std::printf("  comp note-on %d: fw gt %.9g gs %.9g env %.9g, port %.9g %.9g %.9g\n", g, f32(D + 0x98), f32(D + 0x9c), f32(D + 0xa0),
                        port.gainTarget(), port.gain(), port.envelope());
        const int quiet = (int)(rnd() % 4);                  // some notes fade, so the envelope releases
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 8 && (rnd() & 1)) {             // a parameter change while the note sounds
                const XtCompBlock nb2 = xtCompBlock(compParams());
                writeComp(nb2);
                if (!c.call(0x894ee4a0, { OBJ, BLK }, sp)) { std::fprintf(stderr, "comp block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb2);
                ++on2;
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : 1.0f;
            if (quiet == 0 && blkN > 20) amp = 0.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x894fab80, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "comp filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++fn2;
            bool ok = compSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            for (uint32_t i = 0; i < 3266; ++i) ok = ok && same(f32(CB[0] + 4 * i), port.buffer()[i]);
            if (!ok && fb2++ < 6)
                std::printf("  comp filter %d block %d: fw out %.9g %.9g gt %.9g gs %.9g env %.9g, port %.9g %.9g %.9g %.9g %.9g\n", g, blkN,
                            f32(BUF), f32(BUF + 248), f32(D + 0x98), f32(D + 0x9c), f32(D + 0xa0), lr[0], lr[62], port.gainTarget(), port.gain(),
                            port.envelope());
        }
    }
    std::printf("comp note-on and block: %ld cases, %ld different\n", on2, ob2);
    std::printf("comp filter: %ld blocks of 32 frames, %ld different\n", fn2, fb2);
    return counted(ob2 + fb2);
}

// The Limiter (block code 16): the converter (0x894ddd20), then the
// note-on, new blocks (0x894edb20) and the filter (0x894fe450), its ring
// compared
XtLimParams XtCosmCheck::limParams() {
    XtLimParams p;
    p.threshold = (int)(rnd() % 128); p.ratio = (int)(rnd() % 4); p.attack = (int)(rnd() % 128); p.release = (int)(rnd() % 128);
    p.level = (int)(rnd() % 128);
    return p;
}

void XtCosmCheck::writeLim(const XtLimBlock& b) {
    c.wr32(BLK, 16); c.wr32(BLK + 4, (uint32_t)(uint8_t)b.ratio); wf(BLK + 8, b.threshold); wf(BLK + 0xc, b.attack); wf(BLK + 0x10, b.release);
    wf(BLK + 0x14, b.gain);
}

int XtCosmCheck::limConverter() {
    long kb3 = 0, kn3 = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtLimParams p = limParams();
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100); c.write(BLK, z.data(), 0x18);
        c.wr8(IN + 2, (uint8_t)(rnd() & 1)); c.wr8(IN + 3, (uint8_t)(rnd() % 128));
        c.wr16(IN + 0x12, (uint16_t)p.threshold); c.wr16(IN + 0x14, (uint16_t)p.ratio); c.wr16(IN + 0x16, (uint16_t)p.attack);
        c.wr16(IN + 0x18, (uint16_t)p.release); c.wr16(IN + 0x1a, (uint16_t)p.level);
        if (!c.call(0x894ddd20, { IN, OUT }, sp)) { std::fprintf(stderr, "lim converter: %s\n", c.error().c_str()); return 1; }
        writeLim(xtLimBlock(p));
        ++kn3;
        std::vector<uint8_t> fw(0x18), pt(0x18);
        c.read(OUT, fw.data(), 0x18); c.read(BLK, pt.data(), 0x18);
        if (fw != pt && kb3++ < 5)
            std::printf("  lim converter %d %d %d %d %d: fw %08x %08x %08x %08x %08x port %08x %08x %08x %08x %08x\n", p.threshold, p.ratio, p.attack,
                        p.release, p.level, c.rd32(OUT + 4), c.rd32(OUT + 8), c.rd32(OUT + 0xc), c.rd32(OUT + 0x10), c.rd32(OUT + 0x14),
                        c.rd32(BLK + 4), c.rd32(BLK + 8), c.rd32(BLK + 0xc), c.rd32(BLK + 0x10), c.rd32(BLK + 0x14));
    }
    std::printf("lim converter: %ld cases, %ld different\n", kn3, kb3);
    return counted(kb3);
}

bool XtCosmCheck::limSame(const XtCosmLim& port) {
    bool ok = same(f32(D + 0x8c), port.slope()) && same(f32(D + 0x90), port.gain()) && same(f32(D + 0x94), port.smooth())
           && same(f32(D + 0xa0), port.slews()[3]) && (int)c.rd32(D + 4) == port.writeIndex();
    for (uint32_t i = 0; i < 3; ++i) ok = ok && same(f32(D + 0xcc + 4 * i), port.slews()[i]);
    return ok;
}

int XtCosmCheck::limNotes() {
    long ob3 = 0, on3 = 0, fb3 = 0, fn3 = 0;
    for (int g = 0; g < nCases; ++g) {
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t bI = 0; bI < 4; ++bI)
            for (uint32_t i = 0; i < 3267; ++i) wf(CB[bI] + 4 * i, frnd(-1, 1));                    // the last note's junk
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // read by the note-on, unused here
        c.write(BLK, z.data(), 0x18);
        const XtLimBlock b = xtLimBlock(limParams());
        writeLim(b);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "lim note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmLim port;
        port.noteOn(b);
        ++on3;
        bool ok0 = limSame(port);
        for (uint32_t i = 0; i < 3266; ++i) ok0 = ok0 && f32(CB[0] + 4 * i) == 0.0f;
        if (!ok0 && ob3++ < 5)
            std::printf("  lim note-on %d: fw slope %.9g g %.9g s %.9g thr %.9g w %d, port %.9g %.9g %.9g %.9g %d\n", g, f32(D + 0x8c), f32(D + 0x90),
                        f32(D + 0x94), f32(D + 0xcc), (int)c.rd32(D + 4), port.slope(), port.gain(), port.smooth(), port.slews()[0], port.writeIndex());
        const int quiet = (int)(rnd() % 4);                  // some notes fade, so the gain recovers
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 8 && (rnd() & 1)) {             // a parameter change while the note sounds
                const XtLimBlock nb3 = xtLimBlock(limParams());
                writeLim(nb3);
                if (!c.call(0x894ee4a0, { OBJ, BLK }, sp)) { std::fprintf(stderr, "lim block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb3);
                ++on3;
            }
            float lr[64];
            const int ar = (int)(rnd() % 5);
            float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 4.0e8f : ar == 3 ? 2.1e9f : 1.0f;
            if (quiet == 0 && blkN > 20) amp = 0.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            if (ar == 3)                                     // some samples exactly at the threshold
                for (int i = 0; i < 32; i += 1 + (int)(rnd() % 4)) lr[2 * i] = (rnd() & 1) ? f32(D + 0xcc) : -f32(D + 0xcc);
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x894fe450,{ D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "lim filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++fn3;
            bool ok = limSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            for (uint32_t i = 0; i < 3266; ++i) ok = ok && same(f32(CB[0] + 4 * i), port.buffer()[i]);
            if (!ok && fb3++ < 6)
                std::printf("  lim filter %d block %d: fw out %.9g %.9g g %.9g s %.9g, port %.9g %.9g %.9g %.9g\n", g, blkN, f32(BUF), f32(BUF + 248),
                            f32(D + 0x90), f32(D + 0x94), lr[0], lr[62], port.gain(), port.smooth());
        }
    }
    std::printf("lim note-on and block: %ld cases, %ld different\n", on3, ob3);
    std::printf("lim filter: %ld blocks of 32 frames, %ld different\n", fn3, fb3);
    return counted(ob3 + fb3);
}
#endif
