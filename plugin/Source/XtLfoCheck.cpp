// xt_lfo <rom.2.bin> (XT_LFO_MAIN; out of XtLfo.cpp, v667): the firmware's LFO (constructor 0x894f0b40,
// note-on 0x894f0cf0, tick 0x894f1050, note-off 0x894f0810, clock 0x894f0fd0) run in the SH-4 interpreter
// beside the port, for a set of settings, tick by tick.  A rate from 128 on is a note value: a clock then
// comes every clockTicks ticks, some of them late, so that the time between clocks moves.
#ifdef XT_LFO_MAIN
#include "XtLfo.h"
#include "Sh4Interp.h"
#include <bit>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace {

struct LfoCase {
    int wave, rate, offset, delay, mode, fade, off, ticks, clockTicks = 0;
    float tempo = 120.0f;
};

const LfoCase kLfoCases[] = {
    { 0, 64, 2, 0, 0, 0, -1, 400 }, { 1, 64, 2, 0, 0, 0, -1, 400 }, { 2, 80, 2, 0, 0, 0, -1, 400 },
    { 3, 70, 2, 0, 0, 0, -1, 400 }, { 4, 90, 2, 0, 0, 0, -1, 600 }, { 5, 100, 2, 0, 0, 0, -1, 600 },
    { 6, 100, 2, 0, 0, 0, -1, 600 }, { 7, 64, 2, 0, 0, 0, -1, 300 }, { 1, 127, 2, 0, 0, 0, -1, 300 },
    { 1, 0, 2, 0, 0, 0, -1, 200 }, { 1, 64, 0, 0, 0, 0, -1, 200 }, { 1, 64, 4, 0, 0, 0, -1, 200 },
    { 1, 64, 3, 40, 0, 50, -1, 900 }, { 1, 64, 1, 30, 1, 60, -1, 900 }, { 0, 64, 2, 20, 2, 40, 300, 900 },
    { 2, 64, 2, 0, 3, 70, 200, 900 }, { 1, 50, 2, 127, 0, 127, -1, 1500 }, { 3, 64, 2, 0, 2, 0, 100, 300 },
    { 0, 135, 2, 0, 0, 0, -1, 1200, 2, 120.0f }, { 1, 128, 2, 0, 0, 0, -1, 600, 2, 233.4f },
    { 2, 144, 2, 0, 0, 0, -1, 3000, 2, 120.0f }, { 3, 140, 3, 20, 1, 40, 500, 1500, 5, 45.0f },
    { 5, 130, 1, 0, 0, 0, -1, 900, 3, 77.0f }, { 6, 142, 2, 0, 0, 0, -1, 2000, 1, 250.0f },
    { 7, 136, 2, 0, 0, 0, -1, 400, 2, 120.0f },
};

constexpr uint32_t kRam = 0x8C000000, kLfo = kRam, kPrm = kRam + 0x200, kSp = kRam + 0xF0000;

// The float the firmware's LFO holds at an offset
float lfoFloat(Sh4& c, uint32_t offset) {
    return std::bit_cast<float>(c.rd32(kLfo + offset));
}

// A firmware call that must not fail: says which one did
bool fw(Sh4& c, uint32_t at, std::initializer_list<uint32_t> args, const char* what) {
    if (c.call(at, args, kSp)) return true;
    std::fprintf(stderr, "%s: %s\n", what, c.error().c_str());
    return false;
}

// The firmware's LFO made and its note-on run with the case's settings; the seed its constructor drew
bool fwNoteOn(Sh4& c, const LfoCase& k, const XtLfoParams& P, float& seed) {
    c.wr32(0x89f91c48, std::bit_cast<uint32_t>(0.3141f));   // the global chaos generator the constructor draws from
    const std::vector<uint8_t> z(0x100, 0);
    c.write(kLfo, z.data(), z.size());
    if (!fw(c, 0x894f0b40, { kLfo }, "ctor")) return false;
    seed = lfoFloat(c, 0x6c);
    const uint32_t w[8] = { (uint32_t)P.wave, std::bit_cast<uint32_t>(P.rate), std::bit_cast<uint32_t>(P.delayMs),
                            std::bit_cast<uint32_t>(P.fadeMs), (uint32_t)P.keySync, (uint32_t)P.sync,
                            (uint32_t)P.offset, (uint32_t)P.fadeMode };
    c.write(kPrm, w, sizeof w);
    std::memcpy(&c.fb[0][4], &k.tempo, 4);
    return fw(c, 0x894f0cf0, { kLfo, kPrm }, "note-on");
}

// One tick of both, with the case's note-off and clocks where they fall
bool tickBoth(Sh4& c, const LfoCase& k, XtLfo& L, int t) {
    if (t == k.off) {
        c.call(0x894f0810, { kLfo }, kSp);
        L.noteOff();
    }
    if (k.clockTicks && t % k.clockTicks == 0) {
        // past each limit, or about a clock
        const float dt = t % 7 == 0 ? 0.5f : t % 11 == 0 ? 0.001f : 0.000726f * (float)(25 + t % 9);
        std::memcpy(&c.fb[0][4], &dt, 4);
        if (!fw(c, 0x894f0fd0, { kLfo }, "clock")) return false;
        L.clock(dt);
    }
    if (!fw(c, 0x894f1050, { kLfo, 1 }, "tick")) return false;
    L.tick(1);
    return true;
}

bool sameAt(Sh4& c, const LfoCase& k, const XtLfo& L, int t) {
    const float fo = lfoFloat(c, 0x38), fp = lfoFloat(c, 0x40), fa = lfoFloat(c, 0x20);
    const bool clockSame = !k.clockTicks
        || (lfoFloat(c, 0x84) == L.clockStep() && lfoFloat(c, 0x88) == L.clockTarget()
            && lfoFloat(c, 0x8c) == L.clockTime() && (int)c.rd32(kLfo + 0x90) == L.clockWrap()
            && (int)c.rd32(kLfo + 0x94) == L.clockCount());
    if (fo == L.out() && fp == L.phase() && fa == L.amplitude() && clockSame) return true;
    std::printf("  wave %d rate %d t %d: fw out %.8g ph %.8g amp %.8g | port %.8g %.8g %.8g\n", k.wave, k.rate, t,
                fo, fp, fa, L.out(), L.phase(), L.amplitude());
    return false;
}

// One case: 0 identical, 1 different, -1 the firmware's run failed
int runCase(Sh4& c, const LfoCase& k) {
    const XtLfoParams P = xtLfoConvert(k.wave, k.rate, k.offset, k.delay, k.mode, k.fade, true);
    float seed = 0.0f;
    if (!fwNoteOn(c, k, P, seed)) return -1;
    XtLfo L;
    L.noteOn(P, seed, k.tempo);
    int caseBad = 0;
    // note-on itself ticked once with n = 0: compare that state first
    for (int t = 0; t <= k.ticks && caseBad < 3; ++t) {
        if (t > 0 && !tickBoth(c, k, L, t)) return -1;
        if (!sameAt(c, k, L, t)) ++caseBad;
    }
    std::printf("wave %d rate %3d offset %d delay %3d mode %d fade %3d off %4d: %s\n", k.wave, k.rate, k.offset,
                k.delay, k.mode, k.fade, k.off, caseBad ? "DIFFERENT" : "identical");
    return caseBad != 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2 || !xtLfoLoadTables(argv[1])) {
        std::fprintf(stderr, "usage: xt_lfo rom.2.bin\n");
        return 2;
    }
    Sh4 c;
    if (!c.loadRom(argv[1])) return 1;
    c.mapRam(kRam, 0x100000);
    int bad = 0;
    for (const LfoCase& k : kLfoCases) {
        const int r = runCase(c, k);
        if (r < 0) return 1;
        bad += r;
    }
    return bad ? 3 : 0;
}
#endif
