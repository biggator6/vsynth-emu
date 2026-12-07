// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): the MOD section.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

// The MOD section.  The converter on blocks holding what the last one left;
// the object alone, note after note with nothing reset, on buffers the check
// fills, updates with any Type's block; then both voices through the
// firmware's render with the MOD on; then the firmware's own tone note-on.
bool XtAnalogCheck::modConverter(int n, int types) {
    XtModBlock pb;
    for (const uint32_t w : { 0u, 4u, 8u, 0xcu }) c.wr32(MB + w, 0);
    for (int g = 0; g < n; ++g) {
        XtModParams p = modParams((int)(rnd() % (uint32_t)types));
        if (g % 16 == 5) p.type = 5 + (int)(rnd() % 251);
        if (!modConvert(p, MB, pb)) { std::fprintf(stderr, "mod converter: %s\n", c.error().c_str()); return false; }
        ++mcn;
        if (!modBlockSame(MB, pb) && mcb++ < 6)
            std::printf("  mod converter on %d type %d level %d: type %u/%u a %.9g/%.9g b %.9g/%.9g c %.9g/%.9g\n", p.on, p.type, p.level, c.rd32(MB), pb.type, f32(MB + 4), pb.a,
                        f32(MB + 8), pb.b, f32(MB + 0xc), pb.c);
    }
    return true;
}

void XtAnalogCheck::modFill(float* a, int kind) {
    const float amp = kind == 1 ? 3.0e7f : kind == 2 ? 2.0e9f : kind == 3 ? 2.0e10f : 0.0f;
    for (int i = 0; i < 64; ++i) a[i] = amp * frnd(-1, 1);
    if (kind == 4) for (int i = 0; i < 32; ++i) { a[2 * i] = 2.0e9f * frnd(-1, 1); a[2 * i + 1] = 0.0f; }   // one channel only
    if (kind == 5) for (int i = 0; i < 32; ++i) { a[2 * i] = 2.0e9f * frnd(-1, 1); a[2 * i + 1] = a[2 * i]; }   // the same on both
}

bool XtAnalogCheck::modObjCase(int g, const std::vector<int>& types) {
    const int type = types[(size_t)g % types.size()];
    XtModParams p = modParams(type);
    if (!modConvert(p, MOB2, mB1)) { std::fprintf(stderr, "mod: %s\n", c.error().c_str()); return false; }
    if (type == 4 && g % 32 == 9) {               // a type no converter writes: the note-on clears the flag, the chooser takes MIX, the update does nothing
        mB1.type = 5 + rnd() % 8;
        c.wr32(MOB2, mB1.type);
    }
    if (type == 4 && mB1.type == 4 && g % 4 == 1) {   // v from the block, which the converter always sets to 1
        mB1.a = frnd(0, 1);
        wf(MOB2 + 4, mB1.a);
    }
    const bool s1 = rnd() % 4 == 0, s2 = rnd() % 4 == 0, an = rnd() & 1;
    const int tone = type != 2 ? 0 : g % 8 == 1 ? 0 : g % 8 == 2 ? XtModShared::kTones - 1 : (int)(rnd() % XtModShared::kTones);
    c.wr32(MOBJ + 0x3c, (uint32_t)tone);
    if (!c.call(0x894f1b00, { MOBJ, MOB2, s1 ? 1u : 0u, s2 ? 1u : 0u }, sp) || !c.call(0x894f1d90, { MOBJ, an ? 1u : 0u }, sp)) { std::fprintf(stderr, "mod note-on: %s\n", c.error().c_str()); return false; }
    mObj.noteOn(mB1, s1, s2, an, *modPool, tone);
    ++modN;
    if ((!modSame(MOBJ, mObj) || c.rd32(MOBJ + 0x50) != mObj.routine() || c.rd32(MOBJ + 0x10) != kFmL + 1984 * (uint32_t)tone || c.rd32(MOBJ + 0x14) != kFmR + 1984 * (uint32_t)tone) && modB++ < 6) std::printf("  mod %d note-on type %u/%u routine %08x/%08x\n", g, c.rd32(MOBJ), mObj.type(), c.rd32(MOBJ + 0x50), mObj.routine());
    for (int blk = 0; blk < 24; ++blk) {
        if (type == 2 && blk == 22 && rnd() % 4 == 0) {   // c away from its target: it runs away at once, so only for the note's last blocks
            const float cb = frnd(-1, 2);
            c.wr32(MOB2, 2); wf(MOB2 + 4, mB1.a); wf(MOB2 + 8, mB1.b); wf(MOB2 + 0xc, cb);
            mB1.type = 2; mB1.c = cb;
            if (!c.call(0x894f1c60, { MOBJ, MOB2 }, sp)) { std::fprintf(stderr, "mod update: %s\n", c.error().c_str()); return false; }
            mObj.setBlock(mB1);
            ++modN;
        }
        if (blk % 5 == 4) {                       // a new block, of any Type, on the held note
            XtModParams q = modParams((int)(rnd() % 5));
            if (!modConvert(q, MOB2, mB1) || !c.call(0x894f1c60, { MOBJ, MOB2 }, sp)) { std::fprintf(stderr, "mod update: %s\n", c.error().c_str()); return false; }
            mObj.setBlock(mB1);
            ++modN;
            if (!modSame(MOBJ, mObj) && modB++ < 6) std::printf("  mod %d.%d update (type %d)\n", g, blk, q.type);
        }
        float l1[64], l2[64];
        modFill(l1, (int)(rnd() % 6));
        modFill(l2, (int)(rnd() % 6));
        if (type == 3) {                          // the level: the same as the last block's; and a unit either side
            const float was = mObj.lastLevel();
            const int k = blk % 8;
            if (k == 2 && was > 0.0f) {           // one sample carries the sum: it lands on, or near, the last level
                for (float& x : l2) x = 0.0f;
                float y = div(was, K(0x2e7fffff));
                if (blk % 16 == 10) y = std::nextafter(y, 0.0f);
                else if (blk % 16 == 2 && g % 2) y = std::nextafter(y, 1.0e30f);
                l2[2 * (int)(rnd() % 7)] = g % 3 ? y : -y;
            }
        }
        if (type == 2 && blk % 6 == 1 && mObj.current(0) != 0.0f) {   // L's tap exactly on R's newest sample: 48 times full scale, which no voice reaches
            const float aim = -((float)(XtModShared::kTones * XtModShared::kLine) + 0.5f);
            l2[0] = sub(div(aim, mul(mObj.current(0), K(0x33f80000))), K(0x4effffff));
            l1[1] = 2.0e9f * frnd(-1, 1);
        }
        if (mObj.syncOn()) {                      // as the render does
            const uint32_t mask = rnd() % 4 == 0 ? 0u : ((uint32_t)rnd() << 16 | rnd()) & (rnd() % 2 ? ((uint32_t)rnd() << 16 | rnd()) : 0xffffffffu);
            c.wr32(MOBJ + 0x44, mask);
            mObj.setMask(mask);
        }
        c.write(ML1, l1, sizeof l1);
        c.write(ML2, l2, sizeof l2);
        if (!c.call(0x894f1d50, { MOBJ, ML1, ML2, MOUT }, sp)) { std::fprintf(stderr, "mod: %s\n", c.error().c_str()); return false; }
        const bool plainNow = mObj.plain();
        float sum[64];
        std::copy(l1, l1 + 64, sum);
        xtAnalogMix(sum, l2);
        mObj.process(l1, l1, l2);                // in place, as the synth runs it
        ++modD;
        int bad_i = -1;
        if (plainNow) {                          // the synth's shortcut: the routine, at gains of 1, is the plain sum
            ++modPlain;
            if (std::memcmp(sum, l1, sizeof sum) != 0 && modB++ < 6) std::printf("  mod %d.%d: plain, but not the sum\n", g, blk);
        }
        for (int i = 0; i < 64; ++i) {
            if (bad_i < 0 && !same(f32(MOUT + 4 * (uint32_t)i), l1[i])) bad_i = i;
            modPeak = std::fmax(modPeak, std::fabs(l1[i]));
        }
        const bool linesOk = type != 2 || modLinesSame(tone);
        if ((bad_i >= 0 || !modSame(MOBJ, mObj) || (int)c.rd32(MOBJ + 0x30) != mObj.writeIndex() || !linesOk) && modB++ < 6)
            std::printf("  mod %d.%d type %u: first difference at %d: fw %.9g port %.9g; a %.9g/%.9g b %.9g/%.9g w %d/%d lines %d\n", g, blk, mObj.type(), bad_i, bad_i >= 0 ? f32(MOUT + 4 * (uint32_t)bad_i) : 0.0f,
                        bad_i >= 0 ? l1[bad_i] : 0.0f, f32(MOBJ + 0x18), mObj.current(0), f32(MOBJ + 0x1c), mObj.current(1), (int)c.rd32(MOBJ + 0x30), mObj.writeIndex(), linesOk);
    }
    if (type == 2) {                         // all the lines, as a read outside the tone's own depends on them
        for (int i = 0; i < XtModShared::kTones; ++i)
            if (!modLinesSame(i) && modB++ < 6) std::printf("  mod %d: tone %d's lines\n", g, i);
    }
    return true;
}

bool XtAnalogCheck::modObjPass(const char* name, const std::vector<int>& types) {
    modN = modD = modB = modPlain = 0; modPeak = 0;
    for (int g = 0; g < nCases; ++g)
        if (!modObjCase(g, types)) return false;
    std::printf("%s: %ld note-ons and updates, %ld blocks of 32 frames (%ld plain), %ld different (peak %.4g of 2^31)\n", name, modN, modD, modPlain, modB, modPeak / 2147483648.0f);
    bad += modB;
    return true;
}

// both voices through the firmware's render, with the MOD on; then its note-on
bool XtAnalogCheck::modTonePass(const char* name, int type) {
    modType = type;
    xmodPass = false;
    for (const uint32_t w : { 0u, 4u, 8u, 0xcu }) c.wr32(MB + w, 0);   // the block, in step: it keeps what a conversion leaves
    toneB = XtModBlock();
    modL2Blocks = modLaSaw = modSyncBlocks = 0; modL2Max = 0;
    tb_ = tm_ = tl_ = tn_ = 0;
    for (long& w : waveBlocks) w = 0;
    for (int g = 0; g < nCases; ++g)
        if (!toneCase(g)) return false;
    long blocks = 0;
    for (long w : waveBlocks) blocks += w;
    std::printf("%s tone: %d cases, %ld note-ons and updates, %ld oscillator blocks, %ld different; wrap masks %ld different; delay lines %ld different; OSC 2 sounding under the MOD in %ld blocks, peak %.4g of 2^31\n", name, nCases, tn_, blocks, tb_, tm_, tl_, modL2Blocks, modL2Max / 2147483648.0f);
    bad += tb_ + tm_ + tl_;
    oo = on_ = 0;
    for (int g = 0; g < nCases / 2; ++g)
        if (!orderCase(g)) return false;
    std::printf("%s tone note-on: %ld cases, %ld different\n", name, on_, oo);
    bad += oo;
    modType = -1;
    return true;
}

int XtAnalogCheck::mod() {
    if (!modConverter(200000, 5)) return 1;
    std::printf("mod converter: %ld cases, %ld different\n", mcn, mcb);
    bad += mcb;
    c.write(MOBJ, z.data(), 0x100);
    if (!modObjPass("mod mix, ring", { 0, 1 })) return 1;
    if (!modTonePass("mod ring", 1)) return 1;
    modForceC = false;
    if (!modObjPass("mod fm", { 2 })) return 1;
    if (!modTonePass("mod fm", 2)) return 1;
    modForceC = true;
    if (!modObjPass("mod env ring", { 3 })) return 1;
    if (!modTonePass("mod env ring", 3)) return 1;
    if (!modObjPass("mod osc sync", { 4, 4, 0, 1, 3 })) return 1;
    if (!modTonePass("mod osc sync", 4)) return 1;
    std::printf("mod osc sync tone: %ld blocks with OSC 2's mask at OSC 1, LA-SAW to SAW on %ld notes\n", modSyncBlocks, modLaSaw);
    return 0;
}
#endif
