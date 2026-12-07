// xt_cosm's check of the Amp Simulator and the Speaker Simulator (XtCosmCheck.h; out of XtCosm.cpp in v675).
#ifdef XT_COSM_MAIN
#include "XtCosmCheck.h"
#include <cstdio>
#include <vector>

using namespace xtcosmrig;

// The Amp Simulator (block code 4): the converter (0x894dcd80), then the
// note-on, updates, new blocks (0x894ee4a0) and the filter (0x894f8a30,
// the three amps)
XtAmpParams XtCosmCheck::ampParams() {
    XtAmpParams p;
    p.type = (int)(rnd() % 3); p.bass = (int)(rnd() % 128); p.middle = (int)(rnd() % 128); p.treble = (int)(rnd() % 128);
    p.level = (int)(rnd() % 128); p.gain = (int)(rnd() % 128); p.gainLfo = (int)(rnd() % 127) - 63; p.gainEnv = (int)(rnd() % 127) - 63;
    return p;
}

void XtCosmCheck::writeAmp(const XtAmpBlock& b, int cosm) {
    std::vector<uint8_t> z(0x2c, 0);
    c.write(BLK, z.data(), 0x2c);
    c.wr32(BLK, 4); c.wr8(BLK + 4, (uint8_t)b.type); wf(BLK + 8, b.gain); wf(BLK + 0xc, b.gainEnv); c.wr32(BLK + 0x10, cosm ? 11 : 9);
    wf(BLK + 0x14, b.gainLfo); c.wr32(BLK + 0x18, cosm ? 4 : 3); wf(BLK + 0x1c, b.bass); wf(BLK + 0x20, b.middle);
    wf(BLK + 0x24, b.treble); wf(BLK + 0x28, b.level);
}

int XtCosmCheck::ampConverter() {
    long ab3 = 0, an3 = 0;
    for (int k = 0; k < 200000; ++k) {
        const XtAmpParams p = ampParams();
        const int cosm = (int)(rnd() & 1), key = (int)(rnd() % 128);
        const float va = (float)(rnd() % 32769) / 32768.0f, vb = (float)(rnd() % 32769) / 32768.0f;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)cosm); c.wr8(IN + 3, (uint8_t)key);
        const int vals[8] = { p.type, p.bass, p.middle, p.treble, p.level, p.gain, p.gainLfo, p.gainEnv };
        for (int i = 0; i < 8; ++i) c.wr16(IN + 0x12 + 2 * (uint32_t)i, (uint16_t)(int16_t)vals[i]);
        wf(IN + 0x34, va); wf(IN + 0x38, vb);
        if (!c.call(0x894dcd80, { IN, OUT }, sp)) { std::fprintf(stderr, "amp converter: %s\n", c.error().c_str()); return 1; }
        writeAmp(xtAmpBlock(p, va), cosm);
        ++an3;
        std::vector<uint8_t> fw(0x2c), pt(0x2c);
        c.read(OUT, fw.data(), 0x2c); c.read(BLK, pt.data(), 0x2c);
        if (fw != pt && ab3++ < 5) {
            std::printf("  amp converter key %d:", key);
            for (uint32_t i = 0; i < 0x2c; i += 4)
                if (c.rd32(OUT + i) != c.rd32(BLK + i)) std::printf(" +%02x fw %08x port %08x", i, c.rd32(OUT + i), c.rd32(BLK + i));
            std::printf("\n");
        }
    }
    std::printf("amp converter: %ld cases, %ld different\n", an3, ab3);
    return counted(ab3);
}

bool XtCosmCheck::ampSame(const XtCosmAmp& port) {
    bool ok = same(f32(D + 0xbc), port.gain()) && same(f32(D + 0xa4), port.gainTarget());
    for (uint32_t i = 0; i < 4; ++i) ok = ok && same(f32(D + 0x8c + 4 * i), port.slews()[i]);
    for (uint32_t i = 0; i < 10; ++i) ok = ok && same(f32(D + 0x1c + 4 * i), port.state()[i]);
    return ok;
}

int XtCosmCheck::ampNotes() {
    long bb3 = 0, bn3 = 0, cb3 = 0, cn3 = 0;
    for (int g = 0; g < nCases; ++g) {
        const int cosm = (int)(rnd() & 1);
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // slot 1 Gain's
        const float bva = frnd(0, 1);
        const XtAmpBlock b = xtAmpBlock(ampParams(), bva);
        writeAmp(b, cosm);
        const float e1S = frnd(-1, 1), l1 = frnd(-1, 1);
        float o1 = frnd(-1, 1), ol1 = l1;
        const float r1 = frnd(0.2f, 1.0f) / 32.0f;
        wf(EQ + 0x58, e1S); wf(EC + 0x58, frnd(-1, 1)); wf(LQ + 0x38, l1); wf(LC + 0x38, frnd(-1, 1)); wf(EQ + 0x4c, o1);
        wf(EC + 0x4c, frnd(-1, 1)); wf(EQ + 0x54, r1); wf(EC + 0x54, frnd(0.2f, 1.0f) / 32.0f);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "amp note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmAmp port;
        port.noteOn(b, e1S, o1, r1, l1);
        ++bn3;
        if (!ampSame(port) && bb3++ < 5)
            std::printf("  amp note-on %d: fw gain %.9g t %.9g level %.9g, port %.9g %.9g %.9g\n", g, f32(D + 0xbc), f32(D + 0xa4), f32(D + 0x8c),
                        port.gain(), port.gainTarget(), port.slews()[0]);
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 13 || blkN % 14 == 3) {                  // updates
                o1 = frnd(-1, 1); ol1 = frnd(-1, 1);
                const float nr1 = frnd(0.2f, 1.0f) / 32.0f;
                wf(EQ + 0x4c, o1); wf(LQ + 0x38, ol1); wf(EQ + 0x54, nr1);
                c.fb[0][4] = 0x3f800000;
                if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "amp update: %s\n", c.error().c_str()); return 1; }
                port.update(o1, nr1, ol1);
                ++bn3;
                if (!ampSame(port) && bb3++ < 5)
                    std::printf("  amp update %d.%d: fw t %.9g, port %.9g\n", g, blkN, f32(D + 0xa4), port.gainTarget());
            } else if (blkN % 14 == 8 && (rnd() & 1)) {               // a parameter change while the note sounds
                XtAmpParams np = ampParams();
                np.type = b.type;
                const XtAmpBlock nb3 = xtAmpBlock(np, bva);
                writeAmp(nb3, cosm);
                if (!c.call(0x894ee4a0, { OBJ, BLK }, sp)) { std::fprintf(stderr, "amp block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb3, o1, ol1);
                ++bn3;
                if (!ampSame(port) && bb3++ < 5)
                    std::printf("  amp block %d.%d: fw t %.9g, port %.9g\n", g, blkN, f32(D + 0xa4), port.gainTarget());
            }
            float lr[64];
            const int ar = (int)(rnd() % 6);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e7f : ar == 2 ? 1.0e8f : ar == 3 ? 6.0e8f : ar == 4 ? 2.1e9f : 1.0f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x894f8a30, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "amp filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++cn3;
            bool ok = ampSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            if (!ok && cb3++ < 6) {
                std::printf("  amp filter %d block %d type %d: fw out %.9g %.9g gain %.9g, port %.9g %.9g %.9g; states", g, blkN, b.type, f32(BUF),
                            f32(BUF + 248), f32(D + 0xbc), lr[0], lr[62], port.gain());
                for (uint32_t i = 0; i < 10; ++i)
                    if (!same(f32(D + 0x1c + 4 * i), port.state()[i])) std::printf(" [%u] %.9g/%.9g", i, f32(D + 0x1c + 4 * i), port.state()[i]);
                std::printf("\n");
            }
        }
    }
    std::printf("amp note-on, block and update: %ld cases, %ld different\n", bn3, bb3);
    std::printf("amp filter: %ld blocks of 32 frames, %ld different\n", cn3, cb3);
    return counted(bb3 + cb3);
}

// The Speaker Simulator (block code 5): the converter's case (0x894de3b0,
// inline), then the note-on, new blocks (0x894ee4a0) and the filter
// (0x89501300)
int XtCosmCheck::spkConverter() {
    long pb3 = 0, pn3 = 0;
    for (int k = 0; k < 2000; ++k) {
        const int type = k % 12;
        std::vector<uint8_t> z(0x100, 0);
        c.write(IN, z.data(), 0x100); c.write(OUT, z.data(), 0x100);
        c.wr8(IN + 2, (uint8_t)(rnd() & 1)); c.wr8(IN + 3, (uint8_t)(rnd() % 128));
        c.wr16(IN + 0x12, (uint16_t)type);
        if (!c.call(0x894dcef0, { IN, OUT }, sp)) { std::fprintf(stderr, "spk converter: %s\n", c.error().c_str()); return 1; }
        ++pn3;
        if ((c.rd32(OUT) != 5 || c.rd8(OUT + 4) != type) && pb3++ < 5)
            std::printf("  spk converter %d: fw code %u type %u\n", type, c.rd32(OUT), c.rd8(OUT + 4));
    }
    std::printf("spk converter: %ld cases, %ld different\n", pn3, pb3);
    return counted(pb3);
}

bool XtCosmCheck::spkSame(const XtCosmSpk& port) {
    bool ok = true;
    for (uint32_t i = 0; i < 14; ++i) ok = ok && same(f32(D + 0x1c + 4 * i), port.state()[i]);
    return ok;
}

int XtCosmCheck::spkNotes() {
    long qb3 = 0, qn3 = 0, rb3 = 0, rn3 = 0;
    for (int g = 0; g < nCases; ++g) {
        std::vector<uint8_t> z(0x200, 0);
        c.write(OBJ, z.data(), 0x200);
        for (uint32_t o = 0x74; o < 0x150; o += 4) wf(OBJ + o, frnd(-1, 1));                        // the last note's state
        for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
        c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);   // read by the note-on, unused here
        std::vector<uint8_t> zb(0x10, 0);
        c.write(BLK, zb.data(), 0x10);
        XtSpkBlock b;
        b.type = g % 12;
        c.wr32(BLK, 5); c.wr8(BLK + 4, (uint8_t)b.type);
        if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "spk note-on: %s\n", c.error().c_str()); return 1; }
        XtCosmSpk port;
        port.noteOn(b);
        ++qn3;
        if (!spkSame(port) && qb3++ < 5) std::printf("  spk note-on %d: fw state differs\n", g);
        for (int blkN = 0; blkN < 40; ++blkN) {
            if (blkN % 14 == 8 && (rnd() & 1)) {                      // a type change while the note sounds
                XtSpkBlock nb;
                nb.type = (int)(rnd() % 12);
                c.wr8(BLK + 4, (uint8_t)nb.type);
                if (!c.call(0x894ee4a0, { OBJ, BLK }, sp)) { std::fprintf(stderr, "spk block: %s\n", c.error().c_str()); return 1; }
                port.setBlock(nb);
                ++qn3;
                if (c.rd8(OBJ + 0x14) != nb.type && qb3++ < 5) std::printf("  spk block %d.%d: fw type %u\n", g, blkN, c.rd8(OBJ + 0x14));
            }
            float lr[64];
            const int ar = (int)(rnd() % 4);
            const float amp = ar == 0 ? 30000.0f : ar == 1 ? 1.0e9f : ar == 2 ? 1.0f : 2.1e9f;
            for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-amp, amp); lr[2 * i + 1] = frnd(-amp, amp); }
            for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
            if (!c.call(0x89501300, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "spk filter: %s\n", c.error().c_str()); return 1; }
            port.process(lr);
            ++rn3;
            bool ok = spkSame(port);
            for (int i = 0; i < 64; ++i) ok = ok && same(f32(BUF + 4 * (uint32_t)i), lr[i]);
            if (!ok && rb3++ < 6) {
                std::printf("  spk filter %d block %d: fw out %.9g %.9g, port %.9g %.9g; states", g, blkN, f32(BUF), f32(BUF + 248), lr[0], lr[62]);
                for (uint32_t i = 0; i < 14; ++i)
                    if (!same(f32(D + 0x1c + 4 * i), port.state()[i])) std::printf(" [%u] %.9g/%.9g", i, f32(D + 0x1c + 4 * i), port.state()[i]);
                std::printf("\n");
            }
        }
    }
    std::printf("spk note-on and block: %ld cases, %ld different\n", qn3, qb3);
    std::printf("spk filter: %ld blocks of 32 frames, %ld different\n", rn3, rb3);
    return counted(qb3 + rb3);
}
#endif
