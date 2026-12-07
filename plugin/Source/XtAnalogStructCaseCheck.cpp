// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): a Structure Type's case, and the passes over them.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

bool XtAnalogCheck::structCase(int g, int structure, int blocks) {
    Case k[2] = { newCase(false), newCase(false) };
    bool on[2] = { rnd() % 8 != 0, rnd() % 8 != 0 };
    const int mt = (int)(rnd() % 5);
    for (int n = 0; n < 2; ++n) {
        k[n].p.wave = (int)(rnd() % 14);
        if (mt != 0 && k[n].p.wave == 13 && n == 0) k[n].p.wave = 2;   // X-MOD would clear OSC 2 before the MOD; it has its own band below
        if (k[n].p.wave >= 11 || rnd() % 3 == 0) k[n].p.detune = d63();
        if (k[n].p.wave <= 10 && rnd() % 3 == 0) { k[n].p.subOctave = 1 + (int)(rnd() % 3); k[n].p.subLevel = (int)(rnd() % 128); }
    }
    if (g % 8 == 3) k[0].p.wave = 13;        // X-MOD on OSC 1: it reads OSC 2's buffer, in the third Structure after COSM 2
    c.write(TB, std::vector<uint8_t>(0x800, 0).data(), 0x800);
    c.wr32(TB, (uint32_t)structure);
    c.wr32(TB + 4, 0xffffffffu);             // no wave
    for (uint32_t i = 1; i < 8; ++i) c.wr32(TB + 0x24 + (i << 5) + 0x10, 1);   // every LFO key-synced
    mtx = 0;
    // the outputs the note starts from
    for (uint32_t e = 1; e <= 13; ++e) { sEnv[e] = frnd(-1, 1); sRate[e] = rnd() & 1 ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f; sStart[e] = frnd(-1, 1); }
    for (uint32_t l = 1; l <= 7; ++l) sLfo[l] = frnd(-1, 1);
    sAtk[0] = rnd() & 1; sAtk[1] = rnd() & 1;
    const uint32_t oscBlock[2] = { TB + 0x434, TB + 0x508 };
    for (int n = 0; n < 2; ++n) {
        oscIdx = n;
        writeInput(k[n]);
        c.wr8(P + 0xc, (uint8_t)(int8_t)d63()); c.wr8(P + 0x10, (uint8_t)(int8_t)d63());
        c.wr8(P + 0x11, (uint8_t)(int8_t)d63()); c.wr8(P + 0x20, (uint8_t)(int8_t)d63());
        c.wr32(oscBlock[n], on[n] ? 3u : 0u);
        if (on[n] && !c.call(0x894e1920, { P, oscBlock[n] }, sp)) { std::fprintf(stderr, "converter: %s\n", c.error().c_str()); return false; }
    }
    toneB = XtModBlock();
    if (!modConvert(modParams(mt), TB + 0x5dc, toneB)) { std::fprintf(stderr, "MOD: %s\n", c.error().c_str()); return false; }
    // the COSM sections, one in eight on Through: no converter runs for that (0x894de3b0).
    // Each note from zeros: the firmware's one object holds every type's fields, which the
    // note-on clears only in part, and the port's one object per type, so what a note of
    // another type leaves is not modelled (XT_COSM_MAIN does the same, case by case)
    const int key = k[0].key;
    SBlocks cb[2];
    bool cosmOn[2];
    for (int s = 0; s < 2; ++s) {
        c.write(kCosm[s], std::vector<uint8_t>(0x160, 0).data(), 0x160);
        sect[s] = XtCosmSection();
        cosmOn[s] = rnd() % 8 != 0;
        sect[s].type = (int)(rnd() % 16);
        if (s == 1 && g % 8 == 6) { sect[s].type = 4 + (int)(rnd() % 3); cosmOn[s] = true; }   // a band on the types that read the pitch and root
        if (cosmOn[s]) {
            if (!cosmConvert(s, sect[s].type, key, cb[s])) { std::fprintf(stderr, "cosm converter: %s\n", c.error().c_str()); return false; }
            ++sTypes[sect[s].type];
        }
    }
    c.wr32(0x89f91c50, 0); c.wr32(0x89f91c54, 0); c.wr32(0x89fa9094, 0);       // the lists of sounding tones
    sBufNext = 0;
    if (!c.call(0x894f5e60, { TN, TB }, sp)) { std::fprintf(stderr, "tone note-on: %s\n", c.error().c_str()); return false; }
    c.wr32(TN + 0xc, 2);                     // sounding
    ++sNotes[structure];
    // the render's pointer
    if (c.rd32(TN + 0x1770) != (uint32_t)structure || c.rd32(TN + 0x177c) != kRender[structure]) { std::fprintf(stderr, "render: %08x for %d\n", c.rd32(TN + 0x177c), structure); return false; }
    auto ratioOf = [&](int n) {
        const uint32_t Vn = tv[n], e = (uint32_t)n * 4;
        return xtPitchTarget(f32(Vn + 8), sEnv[e + 1], f32(Vn + 0x1c), sLfo[n + 1], f32(Vn + 0x34), f32(Vn + 0xc));
    };
    auto gainOf = [&](int n, bool start) {
        const uint32_t Vn = tv[n], e = (uint32_t)n * 4;
        return xtOscGainTarget(f32(Vn + 0x5c), f32(Vn + 0x54), start && sAtk[n] ? 0.0f : sEnv[e + 4], sLfo[n + 1], f32(Vn + 0x58));
    };
    // the port, in the order of startVoice
    XtAnalogBlock pb[2];
    for (int n = 0; n < 2; ++n) {
        oscIdx = n;
        pb[n] = portBlock(k[n]);
        oscIdx = 0;
        if (n == 1 && on[1] && toneB.type == 4 && pb[1].code == 10) pb[1].code = 2;   // the tone's note-on
        if (!on[n]) { to[n].setRatio(1.0f); continue; }
        const uint32_t e = (uint32_t)n * 4;
        to[n].noteOn(pb[n], ratioOf(n), gainOf(n, false), gainOf(n, true), sEnv[e + 3], sEnv[e + 2], sLfo[n + 1], shared);
    }
    toneMod.noteOn(toneB, false, false, on[0], *modPool, kSTone);
    for (int s = 0; s < 2; ++s)
        if (cosmOn[s]) cosmNoteOn(sect[s], cb[s], to[xtCosmOsc(structure, s)].ratio(), xtCosmRootHz(60, true), s);
    ++sN;
    if (structure == 2 && cosmOn[1] && sect[1].type >= 4 && sect[1].type <= 6 && on[1] && !same(to[0].ratio(), to[1].ratio())) ++sPitch;
    // what each section was given, and the routines: analog voices have no stereo flag
    bool okOn = fieldsSame(0) && fieldsSame(1) && modSame(MODO, toneMod) && c.rd32(MODO + 0x50) == toneMod.routine();
    for (int s = 0; s < 2; ++s) {
        const int osc = xtCosmOsc(structure, s);
        okOn = okOn && same(f32(kCosm[s]), to[osc].ratio()) && same(f32(kCosm[s] + 4), xtCosmRootHz(60, true)) && c.rd32(kCosm[s] + 8) == 0;
        okOn = okOn && c.rd32(kCosm[s] + 0x10) == (cosmOn[s] ? c.rd32(kCosmB[s]) : 0u) && c.rd32(kCosm[s] + 0x148) == c.rd32(0x8987c7ec + 4 * c.rd32(kCosm[s] + 0x10));   // the mono table
    }
    if (!okOn && sB++ < 8)
        std::printf("  struct %d.%d note-on: osc %d %d mod %d/%d ratio %.9g %.9g root %.9g %.9g flags %u %u\n", structure, g, fieldsSame(0), fieldsSame(1), c.rd32(MODO), toneMod.type(),
                    f32(kCosm[0]), f32(kCosm[1]), f32(kCosm[0] + 4), f32(kCosm[1] + 4), c.rd32(kCosm[0] + 8), c.rd32(kCosm[1] + 8));
    for (int blk = 0; blk < blocks; ++blk) {
        if (blk == 9) c.wr32(TB, (uint32_t)(structure + 1) % 3);   // the patch's Structure changes under the note: it keeps its own
        if (blk % 5 == 4) {                  // the tone's update, on new outputs
            for (uint32_t e = 1; e <= 12; ++e) { sEnv[e] = frnd(-1, 1); sRate[e] = rnd() & 1 ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f; wf(envAt(e) + 0x4c, sEnv[e]); wf(envAt(e) + 0x54, sRate[e]); }
            for (uint32_t l = 1; l <= 4; ++l) { sLfo[l] = frnd(-1, 1); wf(lfoAt(l) + 0x38, sLfo[l]); }
            if (!c.call(0x894f75f0, { TN, 1 }, sp)) { std::fprintf(stderr, "tone update: %s\n", c.error().c_str()); return false; }
            for (int n = 0; n < 2; ++n) {
                if (!on[n]) continue;
                const uint32_t e = (uint32_t)n * 4;
                to[n].update(pb[n], ratioOf(n), gainOf(n, false), sEnv[e + 3], sEnv[e + 2], sLfo[n + 1]);
            }
            for (int s = 0; s < 2; ++s) {
                if (!cosmOn[s]) continue;
                const uint32_t ea = 9 + 2 * (uint32_t)s, eb = ea + 1;
                sect[s].update(to[xtCosmOsc(structure, s)].ratio(), sEnv[ea], sRate[ea], sEnv[eb], sRate[eb], sLfo[3 + s]);
            }
            ++sN;
            if ((!fieldsSame(0) || !fieldsSame(1)) && sB++ < 8) std::printf("  struct %d.%d.%d update\n", structure, g, blk);
        }
        sm1 = sm2 = 0xdeadbeef;
        if (!c.call(c.rd32(TN + 0x177c), { TN, BUF }, sp)) { std::fprintf(stderr, "render %d: %s\n", structure, c.error().c_str()); return false; }
        float l1[64] = {}, l2[64] = {}, mix[64] = {};
        uint32_t pm1 = 0, pm2 = 0;
        float pk1 = 0, pk2 = 0;                  // what the MOD and X-MOD were given, the OSCs' with any COSM on them
        bool modDone = false;
        for (const XtToneStep* st = xtToneOrder(structure); *st != XtToneStep::End; ++st) {
            switch (*st) {
            case XtToneStep::Osc2:
                if (on[1]) pm2 = to[1].process(l2);
                break;
            case XtToneStep::Cosm2OnOsc2:
                if (cosmOn[1]) sect[1].process(l2, 1.0f);
                break;
            case XtToneStep::Osc1: {
                uint32_t sync = 0;
                if (toneMod.syncOn()) { sync = pm2; toneMod.setMask(pm2); }
                pk2 = absMax(l2);
                if (on[0]) pm1 = to[0].process(l1, sync, l2);
                break;
            }
            case XtToneStep::Mod:
                pk1 = absMax(l1);
                toneMod.process(mix, l1, l2);
                modDone = true;
                break;
            case XtToneStep::Cosm1:
                if (cosmOn[0]) sect[0].process(modDone ? mix : l1, 1.0f);
                break;
            case XtToneStep::Cosm2:
                if (cosmOn[1]) sect[1].process(mix, 1.0f);
                break;
            case XtToneStep::End:
                break;
            }
        }
        ++sD[structure];
        int bad_i = -1;
        for (int i = 0; i < 64 && bad_i < 0; ++i)
            if (!same(f32(kBuf1 + 4 * (uint32_t)i), l1[i]) || !same(f32(kBuf2 + 4 * (uint32_t)i), l2[i]) || !same(f32(kBufMix + 4 * (uint32_t)i), mix[i])) bad_i = i;
        // what the block ran: the check is no use on zeros
        if (pk2 > 0) {
            ++sOn2[structure];
            if (structure == 2 && on[0] && k[0].p.wave == 13 && cosmOn[1]) ++sXmod;
        }
        if (toneMod.syncOn() && pm2) ++sSync[structure];
        if ((structure == 2 && !on[1] && pk2 > 0) || (structure != 0 && !on[0] && pk1 > 0)) ++sOff;
        sPeak = std::fmax(sPeak, absMax(mix));
        const bool ok = bad_i < 0 && sm1 == pm1 && sm2 == pm2 && fieldsSame(0) && fieldsSame(1) && modSame(MODO, toneMod) && (int)c.rd32(MODO + 0x30) == toneMod.writeIndex() && modLinesSame(kSTone);
        if (!ok && sB++ < 8) {
            std::printf("  struct %d.%d.%d waves %d %d on %d %d mod %u cosm %d:%d %d:%d: first difference at %d, masks %08x/%08x %08x/%08x\n", structure, g, blk, k[0].p.wave, k[1].p.wave, on[0], on[1], toneMod.type(),
                        cosmOn[0], sect[0].type, cosmOn[1], sect[1].type, bad_i, sm1, pm1, sm2, pm2);
            if (bad_i >= 0)
                std::printf("    osc1 %.9g/%.9g osc2 %.9g/%.9g mix %.9g/%.9g\n", f32(kBuf1 + 4 * (uint32_t)bad_i), l1[bad_i], f32(kBuf2 + 4 * (uint32_t)bad_i), l2[bad_i], f32(kBufMix + 4 * (uint32_t)bad_i), mix[bad_i]);
        }
    }
    for (int n = 0; n < 2; ++n) {
        if (!c.call(0x894f1fd0, { tv[n] }, sp)) { std::fprintf(stderr, "stop: %s\n", c.error().c_str()); return false; }
        if (on[n]) to[n].release();
    }
    if (!toneLines() && sB++ < 8) std::printf("  struct %d.%d stop: lines differ\n", structure, g);
    c.wr32(0x89f91c50, 0); c.wr32(0x89f91c54, 0); c.wr32(0x89fa9094, 0);
    return true;
}

int XtAnalogCheck::structures() {
    for (const uint32_t w : { 0u, 4u, 8u, 0xcu }) c.wr32(TB + 0x5dc + w, 0);
    for (int g = 0; g < nCases; ++g)             // each note a Structure other than the last's
        if (!structCase(g, g % 3, 24)) return 1;
    std::printf("structure tone: %ld notes on Type1, %ld on Type2, %ld on Type3, %ld note-ons and updates, blocks %ld %ld %ld, %ld different\n", sNotes[0], sNotes[1], sNotes[2], sN, sD[0], sD[1], sD[2], sB);
    std::printf("structure tone: OSC 2 sounding in %ld %ld %ld blocks, its mask at OSC 1 in %ld %ld %ld, X-MOD reading OSC 2 after COSM 2 in %ld, a COSM making sound on an OSC that is off in %ld, COSM 2 on OSC 2's other pitch on %ld notes (peak %.4g of 2^31)\n",
                sOn2[0], sOn2[1], sOn2[2], sSync[0], sSync[1], sSync[2], sXmod, sOff, sPitch, sPeak / 2147483648.0f);
    std::printf("structure tone: the COSM sections on each type:");
    for (long t : sTypes) std::printf(" %ld", t);
    std::printf("\n");
    // Which OSC's stereo flag picks each section's routines, the mono table (0x8987c7ec) or
    // the stereo one (0x8987c840): the voices' installs hooked to leave the flags the check
    // sets.  The port has only the mono routines, which is what an analog voice takes.
    c.hook(0x894f2010, [&](Sh4& m) { m.wr32(m.r[4] + 0x960, fFlag[m.r[4] == V2 ? 1 : 0]); m.ret(0); });
    for (int st = 0; st < 3; ++st)
        for (uint32_t f = 0; f < 4; ++f) {
            fFlag[0] = f & 1; fFlag[1] = f >> 1;
            c.write(TB, std::vector<uint8_t>(0x800, 0).data(), 0x800);
            c.wr32(TB, (uint32_t)st); c.wr32(TB + 4, 0xffffffffu);
            for (uint32_t i = 1; i < 8; ++i) c.wr32(TB + 0x24 + (i << 5) + 0x10, 1);
            SBlocks cb;
            for (int k = 0; k < 2; ++k)
                if (!cosmConvert(k, 0, 60, cb)) { std::fprintf(stderr, "cosm converter: %s\n", c.error().c_str()); return 1; }
            c.wr32(0x89f91c50, 0); c.wr32(0x89f91c54, 0); c.wr32(0x89fa9094, 0);
            sBufNext = 0;
            if (!c.call(0x894f5e60, { TN, TB }, sp)) { std::fprintf(stderr, "tone note-on: %s\n", c.error().c_str()); return 1; }
            for (int k = 0; k < 2; ++k) {
                ++fN;
                const uint32_t table = fFlag[xtCosmOsc(st, k)] ? 0x8987c840 : 0x8987c7ec;
                if (c.rd32(kCosm[k] + 0x148) != c.rd32(table + 4 * 13) && fB++ < 6) std::printf("  structure %d flags %u %u: COSM %d's routine %08x\n", st, fFlag[0], fFlag[1], k + 1, c.rd32(kCosm[k] + 0x148));
            }
        }
    c.unhook(0x894f2010);
    std::printf("structure stereo flags: %ld routines, %ld different\n", fN, fB);
    bad += fB;
    bad += sB;
    return 0;
}
#endif
