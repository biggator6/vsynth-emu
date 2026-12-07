// xt_cosm's check of the stereo routines (XtCosmCheck.h; out of XtCosm.cpp in v675).
#ifdef XT_COSM_MAIN
#include "XtCosmCheck.h"
#include "XtFloat.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <vector>

using namespace xtcosmrig;
using namespace xtf;

// The stereo routines (the table at 0x898582cc by block code; the chooser 0x894eef70 puts
// them in the object): each type's firmware note-on, updates, new blocks (0x894ee4a0) and
// routine against the port's with its stereo flag, L and R told apart in the input, and
// both channels' states and delay buffers compared
bool XtCosmCheck::stateSame(const float* st, int n) {
    bool ok = true;
    for (uint32_t i = 0; i < (uint32_t)n; ++i) ok = ok && same(f32(D + 0x1c + 4 * i), st[i]) && same(f32(D + 0x54 + 4 * i), st[14 + i]);
    return ok;
}

bool XtCosmCheck::bufSame(uint32_t k, const float* p, int n) {
    bool ok = true;
    for (uint32_t i = 0; i < (uint32_t)n; ++i) ok = ok && same(f32(CB[k] + 4 * i), p[i]);
    return ok;
}

int XtCosmCheck::stereo() {
    long stBad = 0;
    auto runStereo = [&](auto port0, int secType, auto member, const char* name, uint32_t routine, bool buffers, auto draw, auto on, auto upd, auto set, auto proc, auto sameAs) {
        long nb = 0, nn = 0, sb = 0, sn = 0;
        XtCosmSection sec;                                            // for the two words the types share (wordsNow)
        sec.type = secType;
        // a port that has played: its notes must leave nothing of that, as a voice's do
        auto played = port0;
        {
            auto b = draw(false);
            on(played, b, 1.0f, 440.0f, 0.5f, 0.5f, 1.0f / 32.0f, 0.1f, 0.5f, 0.5f, 1.0f / 32.0f, 0.1f);
            for (int n = 0; n < 8; ++n) {
                float lr[64];
                for (float& x : lr) x = frnd(-2.0e9f, 2.0e9f);
                proc(played, lr, nullptr);
            }
        }
        for (int g = 0; g < nStereo; ++g) {
            std::vector<uint8_t> z(0x200, 0);
            c.write(OBJ, z.data(), 0x200); c.write(BLK, z.data(), 0x80);
            for (uint32_t o = 0x74; o <= 0xe8; o += 4) wf(OBJ + o, frnd(-1, 1));               // the last note's states
            for (uint32_t o : { EQ, EC, LQ, LC }) c.write(o, z.data(), 0x100);
            if (buffers && g % 16 == 0)
                for (uint32_t bI = 0; bI < 4; ++bI)
                    for (uint32_t i = 0; i < 3267; ++i) wf(CB[bI] + 4 * i, frnd(-1, 1));       // the last note's junk
            c.wr32(OBJ + 0x150, EQ); c.wr32(OBJ + 0x154, EC); c.wr32(OBJ + 0x158, LQ); c.wr32(OBJ + 0x15c, LC);
            float pitch = pitchOf();
            const float root = xtCosmRootHz((int)(rnd() % 128), (rnd() % 4) == 0);
            wf(OBJ, pitch); wf(OBJ + 4, root);
            auto b = draw(false);
            const float e1S = frnd(-1, 1), e2S = frnd(-1, 1), l1 = frnd(-1, 1), l2 = frnd(-1, 1);
            float o1 = frnd(-1, 1), o2 = frnd(-1, 1), ol1 = l1, ol2 = l2;
            const float r1 = frnd(0.2f, 1.0f) / 32.0f, r2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
            wf(EQ + 0x58, e1S); wf(EC + 0x58, e2S); wf(LQ + 0x38, l1); wf(LC + 0x38, l2); wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2);
            wf(EQ + 0x54, r1); wf(EC + 0x54, r2);
            sec.word8c = f32(D + 0x8c); sec.word90 = f32(D + 0x90);
            if (!c.call(0x894edf70, { OBJ, BLK, 0 }, sp)) { std::fprintf(stderr, "%s stereo note-on: %s\n", name, c.error().c_str()); std::exit(1); }
            auto port = played;
            on(port, b, pitch, root, e1S, o1, r1, l1, e2S, o2, r2, l2);
            ++nn;
            if (!sameAs(port, 0) && nb++ < 3) std::printf("  %s stereo note-on %d differs\n", name, g);
            for (int blkN = 0; blkN < 40; ++blkN) {
                if (blkN % 14 == 13 || blkN % 14 == 3) {              // updates, the pitch moving
                    if (rnd() % 3) pitch = (rnd() & 1) ? pitchOf() : mul(pitch, frnd(0.98f, 1.02f));
                    o1 = frnd(-1, 1); o2 = frnd(-1, 1); ol1 = frnd(-1, 1); ol2 = frnd(-1, 1);
                    const float nr1 = frnd(0.2f, 1.0f) / 32.0f, nr2 = (rnd() & 1) ? 1.0f / 32.0f : frnd(0.2f, 1.0f) / 32.0f;
                    wf(EQ + 0x4c, o1); wf(EC + 0x4c, o2); wf(LQ + 0x38, ol1); wf(LC + 0x38, ol2); wf(EQ + 0x54, nr1); wf(EC + 0x54, nr2);
                    uint32_t pb; std::memcpy(&pb, &pitch, 4);
                    c.fb[0][4] = pb;
                    if (!c.call(0x894ee6a0, { OBJ }, sp)) { std::fprintf(stderr, "%s stereo update: %s\n", name, c.error().c_str()); std::exit(1); }
                    upd(port, pitch, o1, nr1, ol1, o2, nr2, ol2);
                    ++nn;
                    if (!sameAs(port, 1) && nb++ < 3) std::printf("  %s stereo update %d.%d differs\n", name, g, blkN);
                } else if (blkN % 14 == 8 && (rnd() & 1)) {           // a parameter change while the note sounds
                    auto nb2 = draw(true);
                    if (!c.call(0x894ee4a0, { OBJ, BLK }, sp)) { std::fprintf(stderr, "%s stereo block: %s\n", name, c.error().c_str()); std::exit(1); }
                    set(port, nb2, o1, ol1, o2, ol2);
                    ++nn;
                    if (!sameAs(port, 1) && nb++ < 3) std::printf("  %s stereo block %d.%d differs\n", name, g, blkN);
                }
                float lr[64];
                const int ar = (int)(rnd() % 6), ar2 = (int)(rnd() % 6);
                auto ampOf = [](int a) { return a == 0 ? 30000.0f : a == 1 ? 1.0e7f : a == 2 ? 1.0e8f : a == 3 ? 6.0e8f : a == 4 ? 2.1e9f : 1.0f; };
                const float ampL = ampOf(ar), ampR = ampOf(ar2);
                for (int i = 0; i < 32; ++i) { lr[2 * i] = frnd(-ampL, ampL); lr[2 * i + 1] = frnd(-ampR, ampR); }
                for (int i = 0; i < 64; ++i) wf(BUF + 4 * (uint32_t)i, lr[i]);
                float past[3];                                        // what lies after the block, for the Side Band Filters' follower
                for (uint32_t i = 0; i < 3; ++i) { past[i] = frnd(-ampR, ampR); wf(BUF + 0x100 + 4 * i, past[i]); }
                if (!c.call(routine, { D, OBJ + 0x10, OBJ, BUF }, sp)) { std::fprintf(stderr, "%s stereo: %s\n", name, c.error().c_str()); std::exit(1); }
                proc(port, lr, past);
                ++sn;
                bool ok = sameAs(port, blkN % 8 == 7 ? 2 : 1), okL = true, okR = true;
                for (int i = 0; i < 32; ++i) {
                    okL = okL && same(f32(BUF + 8 * (uint32_t)i), lr[2 * i]);
                    okR = okR && same(f32(BUF + 8 * (uint32_t)i + 4), lr[2 * i + 1]);
                }
                if (!(ok && okL && okR) && sb++ < 3)
                    std::printf("  %s stereo case %d block %d: states %s L %s R %s; fw %.9g %.9g port %.9g %.9g\n", name, g, blkN, ok ? "same" : "differ", okL ? "same" : "differs",
                                okR ? "same" : "differs", f32(BUF), f32(BUF + 4), lr[0], lr[1]);
            }
            // what the note leaves in the two words
            sec.*member = port;
            float w8c, w90;
            sec.wordsNow(w8c, w90);
            ++nn;
            if (!(same(w8c, f32(D + 0x8c)) && same(w90, f32(D + 0x90))) && nb++ < 3)
                std::printf("  %s stereo words %d: fw %.9g %.9g port %.9g %.9g\n", name, g, f32(D + 0x8c), f32(D + 0x90), w8c, w90);
        }
        std::printf("%s stereo note-on, block and update: %ld cases, %ld different\n", name, nn, nb);
        std::printf("%s stereo filter: %ld blocks of 32 frames, %ld different\n", name, sn, sb);
        stBad += nb + sb;
    };
    // the slots' common signatures
    auto stOn = [](auto& p, const auto& b, float, float, float e1S, float o1, float r1, float l1, float e2S, float o2, float r2, float l2) { p.noteOn(b, e1S, o1, r1, l1, e2S, o2, r2, l2); };
    auto stUpd = [](auto& p, float, float o1, float r1, float l1, float o2, float r2, float l2) { p.update(o1, r1, l1, o2, r2, l2); };
    auto stSet = [](auto& p, const auto& b, float o1, float l1, float o2, float l2) { p.setBlock(b, o1, l1, o2, l2); };
    auto stOnP = [](auto& p, const auto& b, float pitch, float root, float e1S, float o1, float r1, float l1, float e2S, float o2, float r2, float l2) { p.noteOn(b, pitch, root, e1S, o1, r1, l1, e2S, o2, r2, l2); };
    auto stUpdP = [](auto& p, float pitch, float o1, float r1, float l1, float o2, float r2, float l2) { p.update(pitch, o1, r1, l1, o2, r2, l2); };
    auto stOn0 = [](auto& p, const auto& b, float, float, float, float, float, float, float, float, float, float) { p.noteOn(b); };
    auto stUpd0 = [](auto&, float, float, float, float, float, float, float) {};
    auto stSet0 = [](auto& p, const auto& b, float, float, float, float) { p.setBlock(b); };
    auto stProc1 = [](auto& p, float* lr, const float*) { p.process(lr, true); };
    auto stProcS = [](auto& p, float* lr, const float*) { p.process(lr, 1.0f, true); };

    for (const bool dyn : { false, true }) {
        auto draw = [&](bool) {
            XtTvfParams p;
            p.filter = (int)(rnd() % 12); p.q = (int)(rnd() % 128); p.qLfo = (int)(rnd() % 127) - 63; p.qEnv = (int)(rnd() % 127) - 63;
            p.cutoff = (int)(rnd() % 128); p.keyfollow = (int)(rnd() % 41) - 20; p.cutoffLfo = (int)(rnd() % 127) - 63; p.cutoffEnv = (int)(rnd() % 127) - 63;
            p.qOwn = (int)(rnd() % 127) - 63; p.cutoffOwn = (int)(rnd() % 127) - 63;
            const XtTvfBlock b = dyn ? xtDtvfBlock(p, (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)) : xtTvfBlock(p, (int)(rnd() % 128), frnd(0, 1), frnd(0, 1));
            c.wr32(BLK, dyn ? 14 : 13); wf(BLK + 4, b.q); wf(BLK + 8, b.qEnv); c.wr32(BLK + 0xc, 10); wf(BLK + 0x10, b.qLfo); c.wr32(BLK + 0x14, 3); wf(BLK + 0x18, b.qOwn);
            wf(BLK + 0x1c, b.cutoff); wf(BLK + 0x20, b.cutoffEnv); c.wr32(BLK + 0x24, 9); wf(BLK + 0x28, b.cutoffLfo); c.wr32(BLK + 0x2c, 3); wf(BLK + 0x30, b.cutoffOwn);
            c.wr32(BLK + 0x34, (uint32_t)b.mode);
            return b;
        };
        runStereo(XtCosmTvf{}, dyn ? 1 : 0, &XtCosmSection::tvf, dyn ? "dynamic" : "tvf", dyn ? 0x895038a0 : 0x89503810, false, draw,
                  [&](XtCosmTvf& p, const XtTvfBlock& b, float, float, float e1S, float o1, float r1, float l1, float e2S, float o2, float r2, float l2) {
                      p.noteOn(b, e1S, o1, r1, l1, e2S, o2, r2, l2);
                      p.setFollower(p.qOwnSlewed(), p.cutoffOwnSlewed(), f32(D + 0x98));   // the follower is not cleared: it carries on
                  }, stUpd,
                  [](XtCosmTvf& p, const XtTvfBlock& b, float o1, float l1, float o2, float l2) { p.setBlock(b, o1, l1, o2, l2); }, stProcS,
                  [&](const XtCosmTvf& p, int) {
                      return same(f32(D + 0xbc), p.c1()) && same(f32(D + 0xc0), p.c2()) && same(f32(OBJ + 0xfc), p.target1()) && same(f32(OBJ + 0x100), p.target2())
                          && stateSame(p.state(), 4) && (!dyn || (same(f32(D + 0x90), p.qOwnSlewed()) && same(f32(D + 0x94), p.cutoffOwnSlewed()) && same(f32(D + 0x98), p.level())));
                  });
    }
    runStereo(XtCosmDual{}, 2, &XtCosmSection::dual, "dual", 0x894fd9f0, false,
              [&](bool) { const XtDualBlock b = xtDualBlock(dualParams(), (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)); writeDual(b); return b; }, stOn, stUpd, stSet, stProc1,
              [&](const XtCosmDual& p, int) { return same(f32(D + 0xbc), p.c1()) && same(f32(D + 0xc0), p.c2()) && same(f32(OBJ + 0xfc), p.target1()) && same(f32(OBJ + 0x100), p.target2()) && stateSame(p.state(), 8); });
    runStereo(XtCosmTb{}, 3, &XtCosmSection::tb, "tb", 0x89501aa0, false,
              [&](bool) { const XtTbBlock b = xtTbBlock(tbParams(), (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)); writeTb(b); return b; },
              [&](XtCosmTb& p, const XtTbBlock& b, float, float, float, float o1, float, float l1, float, float o2, float, float l2) {
                  p.noteOn(b, o1, l1, o2, l2);
                  p.setHpWords(f32(D + 0x8c), f32(D + 0x90));   // the note-on leaves them as the last note did
              },
              [](XtCosmTb& p, float, float o1, float, float l1, float o2, float, float l2) { p.update(o1, l1, o2, l2); }, stSet, stProc1,
              [&](const XtCosmTb& p, int) {
                  bool ok = tbSame(p, true);
                  for (uint32_t i = 0; i < 4; ++i) ok = ok && same(f32(D + 0x4c + 4 * i), p.lpState()[4 + i]) && same(f32(D + 0x84 + 4 * i), p.hpState()[4 + i]);
                  return ok;
              });
    runStereo(XtCosmComb{}, 4, &XtCosmSection::comb, "comb", 0x894faa00, true,
              [&](bool) { const XtCombBlock b = xtCombBlock(combParams(), frnd(0, 1), frnd(0, 1)); writeComb(b); return b; }, stOnP, stUpdP, stSet, stProc1,
              [&](const XtCosmComb& p, int level) {
                  return combSame(p) && same(f32(D + 0x6c), p.dc(1)) && (level != 2 || (bufSame(0, p.buffer(0), 3267) && bufSame(2, p.buffer(1), 3267)))
                      && (level != 0 || (bufSame(0, p.buffer(0), 3267) && bufSame(2, p.buffer(1), 3267)));
              });
    for (const bool second : { false, true })
        runStereo(XtCosmSbf{}, second ? 6 : 5, &XtCosmSection::sbf, second ? "sbf2" : "sbf1", second ? 0x89500fc0 : 0x89500940, true,
                  [&, second](bool) { const XtSbfBlock b = xtSbfBlock(sbfParams(second), (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)); writeSbf(b, (int)(rnd() & 1)); return b; }, stOnP, stUpdP, stSet,
                  [](XtCosmSbf& p, float* lr, const float* past) { p.process(lr, 1.0f, true, past); }, [&, second](const XtCosmSbf& p, int level) {
                      bool ok = sbfSame(p, second) && same(f32(D + 0x6c), p.dc(1)) && stateSame(p.state(), second ? 4 : 6);
                      if (level != 1) for (uint32_t k = 0; k < 4; ++k) ok = ok && bufSame(k, p.buffer((int)k), 3267);
                      return ok;
                  });
    runStereo(XtCosmRes{}, 7, &XtCosmSection::res, "res", 0x894ffe4c, false,
              [&](bool) { const XtResBlock b = xtResBlock(resParams(), (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)); writeRes(b, (int)(rnd() & 1)); return b; }, stOn, stUpd, stSet, stProc1,
              [&](const XtCosmRes& p, int) { return resSame(p) && stateSame(p.state(), 12); });
    runStereo(XtCosmFs{}, 8, &XtCosmSection::fs, "fs", 0x894fde84, true,
              [&](bool) { const XtFsBlock b = xtFsBlock(fsParams(), (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)); writeFs(b, (int)(rnd() & 1)); return b; }, stOn, stUpd, stSet, stProc1,
              [&](const XtCosmFs& p, int level) { return fsSame(p) && (level == 1 || (bufSame(0, p.buffer(0), 3266) && bufSame(2, p.buffer(1), 3266))); });
    runStereo(XtCosmLofi{}, 9, &XtCosmSection::lofi, "lofi", 0x894febe0, false,
              [&](bool next) { static XtLofiParams keep; XtLofiParams q = lofiParams(); if (next) { q.bitDown = keep.bitDown; q.rateDown = keep.rateDown; } else keep = q;
                               const XtLofiBlock b = xtLofiBlock(q, (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)); writeLofi(b, (int)(rnd() & 1)); return b; }, stOn, stUpd, stSet, stProcS,
              [&](const XtCosmLofi& p, int) { return lofiSame(p) && stateSame(p.state(), 6); });
    runStereo(XtCosmComp{}, 10, &XtCosmSection::comp, "comp", 0x894fadcc, true,
              [&](bool) { const XtCompBlock b = xtCompBlock(compParams()); writeComp(b); return b; }, stOn0, stUpd0, stSet0, stProcS,
              [&](const XtCosmComp& p, int level) {
                  return compSame(p) && same(f32(D + 0xcc), p.gainTarget(1)) && same(f32(D + 0xd0), p.gain(1)) && same(f32(D + 0xd4), p.envelope(1))
                      && (level == 1 || (bufSame(0, p.buffer(0), 3266) && bufSame(2, p.buffer(1), 3266)));
              });
    runStereo(XtCosmLim{}, 11, &XtCosmSection::lim, "lim", 0x894fe67e, true,
              [&](bool) { const XtLimBlock b = xtLimBlock(limParams()); writeLim(b); return b; }, stOn0, stUpd0, stSet0, stProcS,
              [&](const XtCosmLim& p, int level) {
                  return limSame(p) && same(f32(D + 0x98), p.gain(1)) && same(f32(D + 0x9c), p.smooth(1)) && (level == 1 || (bufSame(0, p.buffer(0), 3266) && bufSame(2, p.buffer(1), 3266)));
              });
    {
        int keepType = 0;
        runStereo(XtCosmWs{}, 12, &XtCosmSection::ws, "ws", 0x89504890, false,
                  [&](bool next) { XtWsParams q = wsParams(); if (next) q.type = keepType; else keepType = q.type;
                                   const XtWsBlock b = xtWsBlock(q, (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)); writeWs(b, (int)(rnd() & 1)); return b; }, stOn, stUpd, stSet, stProcS,
                  [&](const XtCosmWs& p, int) { return wsSame(p) && stateSame(p.state(), 6); });
        for (const bool ds : { false, true })
            runStereo(XtCosmOd{}, 13, &XtCosmSection::od, ds ? "ds" : "od", ds ? 0x894fc7e0 : 0x894ff340, false,
                      [&, ds](bool) { XtOdParams q = odParams(); q.type = ds ? 1 : 0;
                                      const XtOdBlock b = xtOdBlock(q, (int)(rnd() % 128), frnd(0, 1), frnd(0, 1)); writeOd(b, (int)(rnd() & 1)); return b; }, stOn, stUpd, stSet, stProcS,
                      [&](const XtCosmOd& p, int) { return odSame(p) && stateSame(p.state(), 9); });
        runStereo(XtCosmAmp{}, 14, &XtCosmSection::amp, "amp", 0x894fa890, false,
                  [&](bool next) { XtAmpParams q = ampParams(); if (next) q.type = keepType; else keepType = q.type;
                                   const XtAmpBlock b = xtAmpBlock(q, frnd(0, 1)); writeAmp(b, (int)(rnd() & 1)); return b; },
                  [](XtCosmAmp& p, const XtAmpBlock& b, float, float, float e1S, float o1, float r1, float l1, float, float, float, float) { p.noteOn(b, e1S, o1, r1, l1); },
                  [](XtCosmAmp& p, float, float o1, float r1, float l1, float, float, float) { p.update(o1, r1, l1); },
                  [](XtCosmAmp& p, const XtAmpBlock& b, float o1, float l1, float, float) { p.setBlock(b, o1, l1); }, stProcS,
                  [&](const XtCosmAmp& p, int) { return ampSame(p) && stateSame(p.state(), 10); });
        runStereo(XtCosmSpk{}, 15, &XtCosmSection::spk, "spk", 0x895014c0, false,
                  [&](bool) { XtSpkBlock b; b.type = (int)(rnd() % 12); c.wr32(BLK, 5); c.wr8(BLK + 4, (uint8_t)b.type); return b; }, stOn0, stUpd0, stSet0, stProc1,
                  [&](const XtCosmSpk& p, int) { return stateSame(p.state(), 14); });
    }
    return counted(stBad);
}
#endif
