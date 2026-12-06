// xt_env <rom.2.bin> <A> <D> <S> <R> <offTick> <ticks> [curve] (XT_ENV_MAIN; out of XtEnvelope.cpp, v670): runs the
// firmware's envelope (constructor 0x894efdb0, note-on 0x894f0130, tick 0x894efdf0, note-off 0x894f03e0) in the
// SH-4 interpreter beside the port, one tick at a time, and prints the first differences.
// xt_env <rom.2.bin> conv: the time converter (0x894df7b0), the Time KF scale (0x894df760) and the pitch depth
// (0x894e0ce0) against the firmware, exhaustively.
#ifdef XT_ENV_MAIN
#include "XtEnvelope.h"
#include "XtCheckCalls.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kRam = 0x8C000000, kEnv = kRam, kSrc = kRam + 0x100, kSp = kRam + 0xF0000;
constexpr long kFailed = -1;   // a count's value when the firmware's run failed
constexpr int kKnobArgs = 7;   // A D S R offTick ticks [curve]

// A firmware call on the check's stack that must not fail
bool fw(Sh4& c, uint32_t at, std::initializer_list<uint32_t> args, const char* what, uint32_t* r0 = nullptr) {
    return xtCheckCall(c, at, args, kSp, what, r0);
}

// The Time KF scale by std::pow against the firmware's: how many differ (said, not part of the verdict)
long keyScalesByPow(Sh4& c) {
    long n = 0, bad = 0;
    for (int key = 0; key < 128; ++key) {
        for (int kf = -200; kf <= 200; kf += 10) {
            uint32_t r0 = 0;
            if (!fw(c, 0x894df760, { (uint32_t)key, (uint32_t)kf }, "kf scale", &r0)) return kFailed;
            ++n;
            const uint32_t port = xtEnvKeyScale(key, kf);
            if (r0 == port) continue;
            if (bad < 10) std::printf("kf scale key %d kf %d: fw %08x port %08x\n", key, kf, r0, port);
            ++bad;
        }
    }
    std::printf("Time KF scale, std::pow: %ld cases, %ld differ\n", n, bad);
    return bad;
}

// The firmware's own Time KF scales given to the port, as the plugin has them
void takeKeyScales(Sh4& c) {
    std::vector<uint32_t> tab(41 * 128);
    for (int i = 0; i < 41; ++i) {
        for (int key = 0; key < 128; ++key) {
            uint32_t r0 = 0;
            c.call(0x894df760, { (uint32_t)key, (uint32_t)(-200 + 10 * i) }, kSp, &r0);
            tab[(size_t)(i * 128 + key)] = r0;
        }
    }
    xtEnvSetKeyScales(tab.data());
}

// One knob and velocity of the time converter over the sens values and scales: false if the firmware's run failed
bool timeCases(Sh4& c, int knob, int vel, long& n, long& bad) {
    static constexpr uint32_t scales[] = { 0x10000, 0x8000, 0x4a3d, 0xffff, 0x10001,
                                           0x1a000, 0x28000, 0x40000, 0x1,  0x0 };
    for (int sens = -63; sens <= 63; sens += 7) {
        for (const uint32_t sc : scales) {
            uint32_t r0 = 0;
            const uint32_t s32 = (uint32_t)(int32_t)sens;
            if (!fw(c, 0x894df7b0, { (uint32_t)knob, (uint32_t)vel, s32, sc }, "time converter", &r0)) return false;
            ++n;
            const int fwTime = (int)(r0 & 0xffff), pt = xtEnvTime(knob, vel, sens, sc);
            if (fwTime == pt) continue;
            if (bad < 10)
                std::printf("time knob %d vel %d sens %d scale %x: fw %d port %d\n", knob, vel, sens, sc, fwTime, pt);
            ++bad;
        }
    }
    return true;
}

long timeConverter(Sh4& c) {
    long n = 0, bad = 0;
    for (int knob = 0; knob < 128; ++knob) {
        for (int vel = 0; vel < 128; vel += 3) {
            if (!timeCases(c, knob, vel, n, bad)) return kFailed;
        }
    }
    std::printf("time converter: %ld cases, %ld differ\n", n, bad);
    return bad;
}

long pitchDepth(Sh4& c) {
    long bad = 0;
    for (int d = -63; d <= 63; ++d) {
        const float fd = (float)d;
        std::memcpy(&c.fb[0][4], &fd, 4);   // fr4 = depth; result in fr0
        if (!fw(c, 0x894e0ce0, {}, "pitch depth")) return kFailed;
        const float fwCents = std::bit_cast<float>(c.fb[0][0]);
        if (fwCents == xtPitchDepthCents(fd)) continue;
        if (bad < 10) std::printf("pitch depth %d: fw %g port %g\n", d, fwCents, xtPitchDepthCents(fd));
        ++bad;
    }
    std::printf("pitch depth: 127 cases, %ld differ\n", bad);
    return bad;
}

// xt_env rom conv
int converters(const char* rom) {
    if (!xtEnvLoadTables(rom)) return 1;
    Sh4 c;
    if (!c.loadRom(rom)) return 1;
    c.mapRam(kRam, 0x100000);
    if (keyScalesByPow(c) == kFailed) return 1;
    takeKeyScales(c);   // the KF scale is not part of the time converter's verdict once the firmware's values are used
    const long bad = timeConverter(c);
    if (bad == kFailed) return 1;
    const long bad2 = pitchDepth(c);
    if (bad2 == kFailed) return 1;
    return bad || bad2 ? 3 : 0;
}

// The firmware's envelope made and its note-on run with the port's parameters
bool envFwNoteOn(Sh4& cpu, const XtEnvParams& prm) {
    uint32_t words[14] = {};
    words[0] = (uint32_t)prm.curve;
    std::memcpy(&words[1], &prm.scale, 4);
    words[3] = words[4] = 0x00124f80;   // as the converter writes them (sync fields)
    std::memcpy(&words[5], prm.time, 16);
    std::memcpy(&words[9], prm.level, 20);
    cpu.write(kSrc, words, sizeof words);
    return fw(cpu, 0x894efdb0, { kEnv }, "ctor") && fw(cpu, 0x894f0130, { kEnv, kSrc }, "note-on");
}

// Both after tick t: said when they differ, or when `said`; whether they are the same
bool envSameAt(Sh4& cpu, const XtEnvelope& e, int t, bool said) {
    const int fst = (int)cpu.rd32(kEnv), fph = (int)cpu.rd32(kEnv + 0x44);
    const float fo = xtCheckFloat(cpu, kEnv + 0x4c), fc = xtCheckFloat(cpu, kEnv + 0x54);
    const float fon = xtCheckFloat(cpu, kEnv + 0x58), fT = xtCheckFloat(cpu, kEnv + 0x6c);
    const bool same = fst == e.stage() && fph == e.phase16() && fo == e.level() && fc == e.smooth()
                   && fon == e.onsetLevel() && fT == e.stageTime();
    if (!same || said) {
        std::printf("%5d  fw st %d ph %5d out %.8g coef %.6g T %g on %g | ", t, fst, fph, fo, fc, fT, fon);
        std::printf("port st %d ph %5d out %.8g coef %.6g T %g on %g%s\n", e.stage(), e.phase16(), e.level(),
                    e.smooth(), e.stageTime(), e.onsetLevel(), same ? "" : "  <-- differs");
    }
    return same;
}

// One tick of both, the note-off first where it falls: false if the firmware's run failed
bool envTickBoth(Sh4& cpu, XtEnvelope& e, int t, int off) {
    if (t == off) {
        if (!fw(cpu, 0x894f03e0, { kEnv }, "note-off")) return false;
        e.noteOff();
    }
    if (t > 0) {
        if (!fw(cpu, 0x894efdf0, { kEnv, 1 }, "tick")) return false;
        e.tick(1);
    }
    return true;
}

// The firmware's envelope and the port's from note-on, tick by tick: the exit code
int envelope(const char* rom, const int* k) {
    const int off = k[4], ticks = k[5];
    const XtEnvParams prm = xtEnvAdsr(k[0], k[1], k[2], k[3], k[6]);
    Sh4 cpu;
    if (!cpu.loadRom(rom)) return 1;
    cpu.mapRam(kRam, 0x100000);
    if (!envFwNoteOn(cpu, prm)) return 1;
    XtEnvelope e;
    e.noteOn(prm);
    int bad = 0;
    for (int t = 0; t <= ticks && bad < 5; ++t) {
        if (!envTickBoth(cpu, e, t, off)) return 1;
        bad += !envSameAt(cpu, e, t, t % 50 == 0 || t == off);
        if ((int)cpu.rd32(kEnv) == 5 && e.done()) {
            std::printf("%5d  both done\n", t);
            break;
        }
    }
    std::printf(bad ? "DIFFERENT\n" : "identical\n");
    return bad ? 3 : 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[2]) == "conv") return converters(argv[1]);
    int knobs[kKnobArgs] = { 0, 0, 0, 0, 0, 0, 2 };   // the curve 2 when not given
    bool numbers = argc >= 8;
    for (int a = 2; numbers && a < argc && a < 2 + kKnobArgs; ++a) numbers = xtCheckInt(argv[a], knobs[a - 2]);
    if (!numbers) {
        std::fprintf(stderr, "usage: xt_env rom.2.bin A D S R offTick ticks [curve] | xt_env rom.2.bin conv\n");
        return 2;
    }
    if (!xtEnvLoadTables(argv[1])) {
        std::fprintf(stderr, "cannot read the tables\n");
        return 1;
    }
    return envelope(argv[1], knobs);
}
#endif
