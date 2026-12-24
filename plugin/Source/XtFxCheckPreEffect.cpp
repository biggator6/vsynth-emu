// xt_fx control's sampler pre-effects (v724; HARDWARE_FIRMWARE.md {#sampler-pre-effects}).  There is no recording of the
// XT's, so: each type's sound by what the manual says it does (pp. 110-111), a 1 kHz tone through a unit routed for the
// input, its level handed back; and the unit against the reference chip on the same driver, whole states each sample,
// with settings drawn from the manual's ranges between.  XT_FX_MAIN only.
#ifdef XT_FX_MAIN
#include "XtFxCheckUnit.h"
#include <cmath>
#include <numbers>

namespace xtfxcheck {
namespace {
constexpr int kLead = 16537, kRead = 5513;      // samples played, then read: 0.375 s and 0.125 s
constexpr double kTone = 1000.0, kRate = 44100.0, kFull = 2147483000.0;
constexpr double kNear = 0.15;                  // dB: the chip's gains are 16-bit words
constexpr double kLoud = 0.0, kMiddle = -12.0, kQuiet = -48.0;

constexpr XtPreEffect kOff { 0, 0, 0, 0, 0, 0, -48, 0, 0, 0, -60, 0 };
constexpr XtPreEffect kComp { 1, 64, 12, 0, 0, 0, -48, 0, 0, 0, -60, 0 };      // [MAN] p. 104's template Comp
constexpr XtPreEffect kCompUp { 1, 64, 12, 0, 12, 0, -48, 0, 0, 0, -60, 0 };
constexpr XtPreEffect kLimit { 2, 0, 0, 0, 0, 2, -36, 80, 0, 0, -60, 0 };      // and Limiter
constexpr XtPreEffect kLimitUp { 2, 0, 0, 0, 0, 2, -36, 80, 0, 12, -60, 0 };
constexpr XtPreEffect kLimitHigh { 2, 0, 0, 0, 0, 2, -12, 80, 0, 0, -60, 0 };
constexpr XtPreEffect kSuppress { 3, 0, 0, 0, 0, 0, -48, 0, 0, 0, -20, 0 };
constexpr XtPreEffect kSuppressLow { 3, 0, 0, 0, 0, 0, -48, 0, 0, 0, -60, 0 };
constexpr int kRatios = 4;

XtFxSampling fromInput(const XtPreEffect& p) {
    return { 0, 0, true, p };
}

XtFxSampling limitedBy(int ratio) {
    XtPreEffect p = kLimit;
    p[5] = static_cast<int8_t>(ratio);
    return fromInput(p);
}

// The tone's level handed back, in dB, for a tone `dB` going in
double toneBack(XtFxUnit& u, double dB) {
    const double amplitude = std::pow(10.0, dB / 20.0) * kFull;
    double sum = 0.0;
    for (int i = 0; i < kLead + kRead; ++i) {
        const double turn = 2.0 * std::numbers::pi * kTone * i / kRate;
        const auto x = static_cast<int32_t>(amplitude * std::sin(turn));
        const int32_t in[2] = { x, x };
        playInput(u, in);
        const double y = u.sampled()[0] / kFull;
        if (i >= kLead) sum += y * y;
    }
    return 10.0 * std::log10(2.0 * sum / kRead + 1e-20);
}

struct ToneLevels {
    const char* rom;
    int tried = 0, different = 0;
    double at(const XtFxSampling& s, double dB) const {
        const auto u = settledUnit(rom, xtVSynthFx(), {});
        sendAsked(*u, s);
        return toneBack(*u, dB);
    }
    void holds(bool good, const char* what, double have) {
        ++tried;
        different += !good;
        if (!good && xtSwitch("XT_FX_FIRST")) std::printf("  the pre-effects: %s, at %.2f dB\n", what, have);
    }
    void near(const char* what, const XtPreEffect& p, double dB, double want) {
        const double have = at(fromInput(p), dB);
        holds(std::abs(have - want) < kNear, what, have);
    }
    void under(const char* what, const XtPreEffect& p, double dB, double most) {
        const double have = at(fromInput(p), dB);
        holds(have < most, what, have);
    }
    // Each Ratio harder than the one before, chosen with LMT+NS or moved to in it (d-45)
    void ratios() {
        double last = kLoud;
        for (int ratio = 0; ratio < kRatios; ++ratio) {
            const double have = at(limitedBy(ratio), kLoud);
            holds(have < last - 3.0, "a Ratio limits no harder than the one before", have);
            last = have;
            const auto moved = settledUnit(rom, xtVSynthFx(), {});
            sendAsked(*moved, limitedBy((ratio + 2) % kRatios));
            sendAsked(*moved, limitedBy(ratio));
            const double then = toneBack(*moved, kLoud);
            holds(std::abs(then - have) < 0.01, "a Ratio moved isn't the one chosen", then);
        }
    }
};

struct Span {
    int low, size;
};
constexpr std::array<Span, std::tuple_size_v<XtPreEffect>> kDrawn {   // [MAN] pp. 110-111
    { { 0, 4 }, { 0, 128 }, { 0, 128 }, { -50, 101 }, { 0, 25 }, { 0, 4 }, { -60, 61 }, { 0, 128 }, { -50, 101 },
      { 0, 25 }, { -60, 61 }, { 0, 128 } }
};

void drawSampling(XtFxControl& unit, XtFxControl& reference, Rng& r) {
    XtFxSampling s { r.below(4), r.below(49) - 12, false, {} };
    for (size_t i = 0; i < kDrawn.size(); ++i)
        s.preEffect[i] = static_cast<int8_t>(kDrawn[i].low + r.below(kDrawn[i].size));
    for (XtFxControl* c : { &unit, &reference }) {
        c->sample(s);
        c->update();
    }
}
} // namespace

void preEffectsThroughUnit(const char* rom, int randomEvents, uint32_t seed) {
    ToneLevels v { rom };
    v.near("OFF changes a loud tone", kOff, kLoud, kLoud);
    v.under("COMP+NS leaves a loud tone", kComp, kLoud, kLoud - 6.0);
    v.near("COMP+NS changes a quiet tone", kComp, kQuiet, kQuiet);
    v.near("Compressor Level isn't in decibels", kCompUp, kQuiet, kQuiet + 12.0);
    v.near("LMT+NS changes a tone under its threshold", kLimit, kQuiet, kQuiet);
    v.near("Limiter Threshold doesn't move it", kLimitHigh, kMiddle, kMiddle);
    v.under("Limiter Threshold is without effect", kLimit, kMiddle, kMiddle - 6.0);
    v.near("Limiter Level isn't in decibels", kLimitUp, kQuiet, kQuiet + 12.0);
    v.near("NS changes a tone over its threshold", kSuppress, kMiddle, kMiddle);
    v.under("NS leaves a tone under its threshold", kSuppress, kQuiet, kQuiet - 10.0);
    v.near("Noise Suppressor Threshold doesn't move it", kSuppressLow, kQuiet, kQuiet);
    v.ratios();
    std::printf("the sampler's pre-effects' levels: %d samples, %d different\n", v.tried, v.different);
    unitAgainstReference(rom, randomEvents, seed, rom2Way(), "pre-effects", drawSampling);
}
} // namespace xtfxcheck
#endif
