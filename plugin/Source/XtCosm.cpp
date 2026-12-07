// The XT's COSM TVF — see XtCosm.h.  Single precision as the SH-4 computes
// it (XtFloat.h).
#include "XtCosm.h"
#include "XtFloat.h"
#include "XtOsc.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>

namespace {

constexpr uint32_t kRomBase = 0x89300000;
// the cutoff table (129 floats) and the cap by Q (128 floats), 0x894eecb0
constexpr uint32_t kCutTab = 0x897d1264, kCapTab = 0x897d1468;
// the TB Filter: the exp2 tables (0x894ec090), read as one span from
// 0x897d0228 to the cap table's end (2^(i/256), 2^(i/65536), their inverses,
// 2^i, 2^−i); the gain table (128 shorts, 0x894de110)
constexpr uint32_t kExpTab = 0x897d0228, kGainTab = 0x897cfcb8;
constexpr int kExpN = (int)((kCapTab + 128 * 4 - kExpTab) / 4);
// the Comb Filter's octave factors (5 floats: 4, 2, 1, ½, ¼)
constexpr uint32_t kOctTab = 0x897d1868;
constexpr int kCombLen = 3267;                 // the delay buffer (0x894ecb00)
// the Resonator's coefficients, per Filter Type six (f, d, g) (0x894ffa10);
// the firmware expf's two polynomials (0x89531a28)
constexpr uint32_t kResTab = 0x897d4b80, kExpPTab = 0x897eeebc, kExpQTab = 0x897eeed8;
// the Frequency Shifter's sine table (129 floats, 128 a cycle) and Hilbert
// taps (32 floats), 0x894fda60
constexpr uint32_t kSinTab = 0x897d3dec, kHilbTab = 0x897d45f0;
// Lo-Fi's Balance curve (128 floats), and by Rate Down its hold masks (bytes)
// and lowpass coefficients, by Bit Down its scales 2^−b and 2^b (0x894edd60)
constexpr uint32_t kLofiBalTab = 0x897d1668, kLofiMaskTab = 0x897d187c, kLofiCoefTab = 0x897d1894, kLofiDownTab = 0x897d18ac,
                   kLofiUpTab = 0x897d18ec;
// the Limiter's slopes above the threshold by Ratio (4 floats, 0x894edb20)
constexpr uint32_t kLimSlopeTab = 0x897d1884;
// Wave Shape's three curves (128 floats each, 0x89503980)
constexpr uint32_t kWsCurveTab = 0x897d3ff0;
// the Speaker Simulator's coefficients, 27 floats per Speaker Type (0x89501300)
constexpr uint32_t kSpkTab = 0x897d4670;

struct Tables {
    float cut[129], cap[128];
    float exp[kExpN];
    uint16_t gain[128];
    float oct[5];
    float keySq[41][128];                       // xtCosmSetKeySquares
    float res[3][18];
    float expP[7], expQ[7];
    float sine[129], hilb[32];
    float lofiBal[128], lofiCoef[6], lofiDown[16], lofiUp[16];
    int8_t lofiMask[6];
    float limSlope[4];
    float wsCurve[3][128];
    float spk[12][27];
    bool ok = false, keySqOk = false;
} T;

using namespace xtf;
inline float fmac(float a, float b, float c) { return add(mul(a, b), c); }   // FMAC: the product, then the sum
inline float sq63(int d) {                                                    // (d/63)·|d/63|
    const float v = div(flt(d), 63.0f);
    return mul(0.0f > v ? -v : v, v);
}
inline int clampi(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
constexpr float K(uint32_t u) { return std::bit_cast<float>(u); }               // a constant as rom.2 stores it
// A cutoff with its keyfollow (0x894dc660): (key − 60)·KF·10/100/127 + Cutoff/127, within 0…1
inline float keyCutoff(int cutoff, int kf, int key) {
    const int c = clampi((int16_t)cutoff, 0, 127);
    float f = div(div(mul(flt((int16_t)(key - 60)), flt((int16_t)(kf * 10))), 100.0f), 127.0f);
    f = add(add(f, div(flt(c), 127.0f)), 0.0f);
    return f > 1.0f ? 1.0f : (0.0f > f ? 0.0f : f);
}
inline float qValue(int q) { return add(div(mul(flt(clampi((int16_t)q, 0, 127)), 0.984375f), 127.0f), -1.0f); }
inline float envDepth(float vel, int d) {                                    // vel × (d/63)·|d/63|, d as stored
    const float v = div(flt((int16_t)d), 63.0f);
    return mul(vel, mul(0.0f > v ? -v : v, v));
}

// A block's channel as a routine sees it.  The mono routines read L and write both.
// The stereo ones (the table at 0x8987c840, picked at note-on by 0x894eef70) run L and R
// apart, each on its own states and delay buffers, on the block's ramps from the same
// start: so here one pass per channel, the ramps set back for the second.
struct Chan {
    float* lr;
    int c;
    bool stereo;
    float in(int i) const { return lr[2 * i + c]; }
    void out(int i, float y) const {
        lr[2 * i + c] = y;
        if (!stereo) lr[2 * i + 1] = y;
    }
};
inline int passes(bool stereo) { return stereo ? 2 : 1; }

// The stereo follower (0x89501850), for the Side Band Filters: Σ|x| over the block's words,
// but each of its four rounds reads sixteen words and steps seventeen, so words 16, 33 and 50
// are skipped and the last round runs three words past the block (`past`: what lies there,
// absent a run of zeros).  The firmware's quirk, kept.
float sumBoth(const float* lr, const float* past) {
    float sum = 0.0f;
    for (int j = 0; j < 4; ++j)
        for (int i = 0; i < 16; ++i) {
            const int k = 17 * j + i;
            const float x = k < 64 ? lr[k] : past ? past[k - 64] : 0.0f;
            sum = add(sum, x < 0.0f ? -x : x);
        }
    return sum;
}

// The kernels (0x89502050…0x89502840; stereo 0x89502a00…0x895037a0): 32 frames, the
// coefficients stepped before every fourth frame; s[0..3] the states at D+0x1c…0x28
// (R's at D+0x54…0x60).
void stage24(const Chan& lr, float* s, float& c1, float& c2, float d1, float d2, int mode) {
    float a = s[0], b = s[1], d = s[2], e = s[3];
    for (int i = 0; i < 32; ++i) {
        if ((i & 3) == 0) { c1 = add(c1, d1); c2 = add(c2, d2); }
        const float x = lr.in(i);
        b = fmac(a, c2, b);
        float t = mul(-x, c1);
        t = sub(t, b);
        t = fmac(a, c1, t);
        a = fmac(c2, t, a);
        e = fmac(c2, d, e);
        float in2 = t;                                 // HP24
        if (mode == 0) in2 = b;                        // LP24
        else if (mode == 1) in2 = a;                   // BP24
        else if (mode == 3) in2 = add(t, lr.stereo ? b : a);   // NOTCH24 (the stereo one takes b)
        else if (mode == 4) in2 = lr.stereo ? add(-t, b) : sub(t, a);   // PEAK24
        float u = sub(in2, e);
        u = fmac(c1, d, u);
        d = fmac(u, c2, d);
        float y = u;                                   // HP24
        if (mode == 0) y = e;
        else if (mode == 1) y = d;
        else if (mode == 3) y = add(u, e);
        else if (mode == 4) y = lr.stereo ? -sub(u, e) : sub(u, e);
        lr.out(i, y);
    }
    s[0] = a; s[1] = b; s[2] = d; s[3] = e;
}

void stage12(const Chan& lr, float* s, float& c1, float& c2, float d1, float d2, int mode) {
    const float k = fmac(-c1, 0.5f, 0.5f);             // the input gain, from c1 at the block's start
    float a = s[0], b = s[1];
    for (int i = 0; i < 32; ++i) {
        if ((i & 3) == 0) { c1 = add(c1, d1); c2 = add(c2, d2); }
        const float x = lr.in(i);
        b = fmac(a, c2, b);
        float t = mode == 5 && !lr.stereo ? mul(x, k) : mul(-x, k);  // the mono LP12 keeps the sign; the stereo one (0x895031b0) does not
        t = sub(t, b);
        t = fmac(a, c1, t);
        a = fmac(t, c2, a);
        float y = t;                                   // HP12
        if (mode == 5) y = b;
        else if (mode == 6) y = a;
        else if (mode == 8) y = add(t, b);
        else if (mode == 9) y = lr.stereo ? -sub(t, b) : sub(t, b);
        lr.out(i, y);
    }
    s[0] = a; s[1] = b;
}

void stage6(const Chan& lr, float* s, float& c2, float d2, bool hp) {
    float a = s[0];
    for (int i = 0; i < 32; ++i) {
        if ((i & 3) == 0) c2 = add(c2, d2);
        const float y = sub(lr.in(i), a);
        a = fmac(y, c2, a);
        lr.out(i, hp ? y : a);
    }
    s[0] = a;
}

// The Dual Filter's kernels (0x894fcbe0 LPF/HPF, 0x894fcd70 LPF->HPF,
// 0x894fcef0 BPF/BPF): per filter two of the TVF's 24-dB stages, the input
// times Q; c1, c2 the filters' cutoffs, stepped before every fourth frame.
// Filter 1 is LP24 (BP24 for BPF/BPF), Filter 2 HP24 (BP24), on the input or,
// for LPF->HPF, on Filter 1's output; the output their sum (or Filter 2's).
void dual(const Chan& lr, float* s, float& c1, float& c2, float d1, float d2, float q1, float q2, int mode) {
    float s0 = s[0], s1 = s[1], s2 = s[2], s3 = s[3], s4 = s[4], s5 = s[5], s6 = s[6], s7 = s[7];
    for (int i = 0; i < 32; ++i) {
        if ((i & 3) == 0) { c1 = add(c1, d1); c2 = add(c2, d2); }
        const float x = lr.in(i);
        s1 = fmac(c1, s0, s1);
        float t = sub(mul(x, q1), s1);
        t = fmac(q1, s0, t);
        s0 = fmac(c1, t, s0);
        s3 = fmac(c1, s2, s3);
        float u = sub(mode == 2 ? s0 : s1, s3);
        u = fmac(q1, s2, u);
        s2 = fmac(c1, u, s2);
        s5 = fmac(c2, s4, s5);
        float t2 = sub(mul(mode == 1 ? s3 : x, q2), s5);
        t2 = fmac(q2, s4, t2);
        s4 = fmac(c2, t2, s4);
        s7 = fmac(c2, s6, s7);
        float u2 = sub(mode == 2 ? s4 : t2, s7);
        u2 = fmac(q2, s6, u2);
        s6 = fmac(c2, u2, s6);
        const float y = mode == 0 ? add(u2, s3) : mode == 1 ? u2 : add(s6, s2);
        lr.out(i, y);
    }
    s[0] = s0; s[1] = s1; s[2] = s2; s[3] = s3; s[4] = s4; s[5] = s5; s[6] = s6; s[7] = s7;
}

// 2^x through rom.2's tables (0x894ec090): for x ≥ 0, i = trunc(x) and the
// fraction's 16 bits f, 2^(f>>8 /256) · 2^i · 2^((f&255)/65536); for x < 0
// the same of −x through the inverse tables.  An i past the 2^i table reads
// on, as the firmware does.
float exp2t(float x) {
    const bool neg = 0.0f > x;
    if (neg) x = -x;
    const int i = ftrc(x);
    const int f = ftrc(mul(sub(x, flt(i)), 65536.0f));
    const int hi = neg ? 512 : 0, lo = neg ? 768 : 256, in = neg ? 1031 : 1024;
    const float a = T.exp[clampi(hi + (f >> 8), 0, kExpN - 1)], b = T.exp[clampi(in + i, 0, kExpN - 1)];
    return mul(mul(a, b), T.exp[clampi(lo + (f & 255), 0, kExpN - 1)]);
}

// FIPR as the interpreter forms it: the products summed in double, each sum
// rounded toward zero (the FPU mode), then the float toward zero.
inline double addRz(double x, double y) {
    const double s = x + y;
    if (nearest()) return s;
    const double bb = s - x, err = (x - (s - bb)) + (y - bb);
    return err != 0.0 && (s > 0.0 ? err < 0.0 : err > 0.0) ? std::nextafter(s, 0.0) : s;
}
inline float clampf(float x, float lo, float hi) {             // 0x89501900
    if (lo > x) x = lo;
    if (x > hi) x = hi;
    return x;
}
inline float fracOf(float x) { return sub(x, flt(ftrc(x))); }

inline float fipr(float a0, float a1, float a2, float a3, float b0, float b1, float b2, float b3) {
    double s = (double)a0 * b0;
    s = addRz(s, (double)a1 * b1);
    s = addRz(s, (double)a2 * b2);
    s = addRz(s, (double)a3 * b3);
    return rnd(s);
}

} // namespace

bool xtCosmLoadTables(const char* romPath) {
    T.ok = false;
    FILE* f = romPath ? std::fopen(romPath, "rb") : nullptr;
    if (!f) return false;
    const bool ok = std::fseek(f, (long)(kCutTab - kRomBase), SEEK_SET) == 0 && std::fread(T.cut, 4, 129, f) == 129
                 && std::fseek(f, (long)(kCapTab - kRomBase), SEEK_SET) == 0 && std::fread(T.cap, 4, 128, f) == 128
                 && std::fseek(f, (long)(kExpTab - kRomBase), SEEK_SET) == 0 && std::fread(T.exp, 4, kExpN, f) == (size_t)kExpN
                 && std::fseek(f, (long)(kGainTab - kRomBase), SEEK_SET) == 0 && std::fread(T.gain, 2, 128, f) == 128
                 && std::fseek(f, (long)(kOctTab - kRomBase), SEEK_SET) == 0 && std::fread(T.oct, 4, 5, f) == 5
                 && std::fseek(f, (long)(kResTab - kRomBase), SEEK_SET) == 0 && std::fread(T.res, 4, 54, f) == 54
                 && std::fseek(f, (long)(kExpPTab - kRomBase), SEEK_SET) == 0 && std::fread(T.expP, 4, 7, f) == 7
                 && std::fseek(f, (long)(kExpQTab - kRomBase), SEEK_SET) == 0 && std::fread(T.expQ, 4, 7, f) == 7
                 && std::fseek(f, (long)(kSinTab - kRomBase), SEEK_SET) == 0 && std::fread(T.sine, 4, 129, f) == 129
                 && std::fseek(f, (long)(kHilbTab - kRomBase), SEEK_SET) == 0 && std::fread(T.hilb, 4, 32, f) == 32
                 && std::fseek(f, (long)(kLofiBalTab - kRomBase), SEEK_SET) == 0 && std::fread(T.lofiBal, 4, 128, f) == 128
                 && std::fseek(f, (long)(kLofiMaskTab - kRomBase), SEEK_SET) == 0 && std::fread(T.lofiMask, 1, 6, f) == 6
                 && std::fseek(f, (long)(kLofiCoefTab - kRomBase), SEEK_SET) == 0 && std::fread(T.lofiCoef, 4, 6, f) == 6
                 && std::fseek(f, (long)(kLofiDownTab - kRomBase), SEEK_SET) == 0 && std::fread(T.lofiDown, 4, 16, f) == 16
                 && std::fseek(f, (long)(kLofiUpTab - kRomBase), SEEK_SET) == 0 && std::fread(T.lofiUp, 4, 16, f) == 16
                 && std::fseek(f, (long)(kLimSlopeTab - kRomBase), SEEK_SET) == 0 && std::fread(T.limSlope, 4, 4, f) == 4
                 && std::fseek(f, (long)(kWsCurveTab - kRomBase), SEEK_SET) == 0 && std::fread(T.wsCurve, 4, 384, f) == 384
                 && std::fseek(f, (long)(kSpkTab - kRomBase), SEEK_SET) == 0 && std::fread(T.spk, 4, 12 * 27, f) == 12 * 27;
    std::fclose(f);
    T.ok = ok;
    return ok;
}

bool xtCosmTablesLoaded() { return T.ok; }

XtTvfBlock xtTvfBlock(const XtTvfParams& p, int key, float velA, float velB) {
    XtTvfBlock b;
    b.mode = p.filter;
    b.cutoff = keyCutoff(p.cutoff, p.keyfollow, key);
    b.cutoffLfo = sq63(clampi((int16_t)p.cutoffLfo, -63, 63));
    b.cutoffEnv = envDepth(velA, p.cutoffEnv);
    b.q = qValue(p.q);
    b.qLfo = sq63(clampi((int16_t)p.qLfo, -63, 63));
    b.qEnv = envDepth(velB, p.qEnv);
    return b;
}

XtTvfBlock xtDtvfBlock(const XtTvfParams& p, int key, float velA, float velB) {
    XtTvfBlock b = xtTvfBlock(p, key, velA, velB);   // the same sums at the same places
    b.dynamic = true;
    const float qo = div(flt((int16_t)p.qOwn), 63.0f), co = div(flt((int16_t)p.cutoffOwn), 63.0f);
    b.qOwn = mul(0.0f > qo ? -qo : qo, qo);
    b.cutoffOwn = mul(0.0f > co ? -co : co, co);
    return b;
}

float xtCosmVelocity(int velocity, int patchSens, int patchCurve) {
    return div(flt(xtVelCurveValue(velocity, xtVelSens(patchSens), xtVelCurve(patchCurve))), 32768.0f);
}

float xtTvfQ(float q, float envDepth, float env, float lfoDepth, float lfo) {
    float x = fmac(envDepth, env, q);
    x = fmac(lfoDepth, lfo, x);
    if (-1.0f > x) x = -1.0f;                          // 0x89501900
    if (x > -0.015625f) x = -0.015625f;
    return x;
}

float xtTvfCutoff(float cutoff, float envDepth, float env, float lfoDepth, float lfo, float q) {
    float y = fmac(envDepth, env, cutoff);
    y = fmac(lfoDepth, lfo, y);
    return xtTvfCoef(y, q);
}

float xtTvfCoef(float y, float q) {
    if (0.0f > y) return 0.0f;
    const float z = mul(y, 127.0f);
    int i = ftrc(z);
    const float frac = sub(z, flt(ftrc(z)));
    if (i > 127) i = 127;
    const int j = ftrc(mul(-q, 127.0f));
    const float c = fmac(T.cut[i], sub(1.0f, frac), mul(T.cut[i + 1], frac));
    const float cap = T.cap[127 - j];
    return c > cap ? cap : c;
}

void XtCosmTvf::noteOn(const XtTvfBlock& b, float qEnvStart, float qEnvOut, float qRate, float qLfo,
                       float cutEnvStart, float cutEnvOut, float cutRate, float cutLfo) {
    for (float& x : s) x = 0.0f;
    cur1 = xtTvfQ(b.q, b.qEnv, qEnvStart, b.qLfo, qLfo);
    cur2 = xtTvfCutoff(b.cutoff, b.cutoffEnv, cutEnvStart, b.cutoffLfo, cutLfo, cur1);
    rate1 = mul(qRate, 4.0f);
    rate2 = mul(cutRate, 4.0f);
    setBlock(b, qEnvOut, qLfo, cutEnvOut, cutLfo);
    qOwnS = b.qOwn;                                   // 0x894edf70, type 14: the slews start at the block's depths
    cutOwnS = b.cutoffOwn;
}

void XtCosmTvf::setBlock(const XtTvfBlock& b, float qEnv, float qLfo, float cutEnv, float cutLfo) {
    blk = b;
    targets(qEnv, qLfo, cutEnv, cutLfo);
}

void XtCosmTvf::update(float qEnv, float qRate, float qLfo, float cutEnv, float cutRate, float cutLfo) {
    rate1 = mul(qRate, 4.0f);
    rate2 = mul(cutRate, 4.0f);
    targets(qEnv, qLfo, cutEnv, cutLfo);
}

void XtCosmTvf::targets(float qEnv, float qLfo, float cutEnv, float cutLfo) {
    if (blk.dynamic) {                                // the raw sums (0x894eda10, 0x894eeda0)
        tgt1 = fmac(blk.qLfo, qLfo, fmac(blk.qEnv, qEnv, blk.q));
        tgt2 = fmac(blk.cutoffLfo, cutLfo, fmac(blk.cutoffEnv, cutEnv, blk.cutoff));
        return;
    }
    tgt1 = xtTvfQ(blk.q, blk.qEnv, qEnv, blk.qLfo, qLfo);
    tgt2 = xtTvfCutoff(blk.cutoff, blk.cutoffEnv, cutEnv, blk.cutoffLfo, cutLfo, tgt1);
}

void XtCosmTvf::setState(const float st[4], float c1, float c2, float t1, float t2, float r1, float r2) {
    for (int i = 0; i < 4; ++i) s[i] = st[i];
    cur1 = c1; cur2 = c2; tgt1 = t1; tgt2 = t2; rate1 = r1; rate2 = r2;
}

void XtCosmTvf::process(float* lr, float scale, bool stereo) {
    float t1 = tgt1, t2 = tgt2;
    if (blk.dynamic) {
        // the follower (0x895017e0): Σ|L|, every eighth frame twice
        float sum = 0.0f;
        for (int i = 0; i < 32; ++i) {
            const float a = lr[2 * i] < 0.0f ? -lr[2 * i] : lr[2 * i];
            sum = add(sum, a);
            if ((i & 7) == 7) sum = add(sum, a);
        }
        const float level = mul(mul(sum, scale), 0x1.fffffep-35f);       // 0x2e7fffff
        lev = fmac(0.1f, sub(level, lev), lev);
        constexpr float kSlew = 0x1.0624dcp-10f;       // 0.001 as rom.2 stores it (0x3a83126e, a unit below)
        qOwnS = fmac(kSlew, sub(-blk.qOwn, qOwnS), qOwnS);
        cutOwnS = fmac(kSlew, sub(blk.cutoffOwn, cutOwnS), cutOwnS);
        float q = sub(tgt1, mul(qOwnS, lev));
        if (-1.0f > q) q = -1.0f;
        if (q > -0.015625f) q = -0.015625f;
        t1 = q;
        t2 = xtTvfCoef(fmac(lev, cutOwnS, tgt2), q);
    }
    const float d1 = mul(rate1, sub(t1, cur1)), d2 = mul(rate2, sub(t2, cur2));
    const int m = blk.mode;
    const float c10 = cur1, c20 = cur2;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan x{ lr, ch, stereo };
        float* const st = s + 14 * ch;
        cur1 = c10; cur2 = c20;
        if (m >= 0 && m <= 4) stage24(x, st, cur1, cur2, d1, d2, m);
        else if (m >= 5 && m <= 9) stage12(x, st, cur1, cur2, d1, d2, m);
        else if (m == 10 || m == 11) stage6(x, st, cur2, d2, m == 11);
    }
}

XtDualBlock xtDualBlock(const XtDualParams& p, int key, float velA, float velB) {
    XtDualBlock b;
    b.mode = (int16_t)p.type;
    b.cut1 = keyCutoff(p.freq1, p.kf1, key);
    b.q1 = qValue(p.q1);
    b.lfo1 = sq63(clampi((int16_t)p.lfo1, -63, 63));
    b.env1 = envDepth(velA, p.env1);
    b.cut2 = keyCutoff(p.freq2, p.kf2, key);
    b.q2 = qValue(p.q2);
    b.lfo2 = sq63(clampi((int16_t)p.lfo2, -63, 63));
    b.env2 = envDepth(velB, p.env2);
    return b;
}

void XtCosmDual::noteOn(const XtDualBlock& b, float env1Start, float env1Out, float r1, float lfo1,
                        float env2Start, float env2Out, float r2, float lfo2) {
    for (float& x : s) x = 0.0f;
    cur1 = xtTvfCutoff(b.cut1, b.env1, env1Start, b.lfo1, lfo1, b.q1);
    cur2 = xtTvfCutoff(b.cut2, b.env2, env2Start, b.lfo2, lfo2, b.q2);
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    setBlock(b, env1Out, lfo1, env2Out, lfo2);
    q1Start = b.q1;                                   // 0x894edf70, type 12: D+0x90
}

void XtCosmDual::setBlock(const XtDualBlock& b, float env1, float lfo1, float env2, float lfo2) {
    blk = b;
    targets(env1, lfo1, env2, lfo2);
}

void XtCosmDual::update(float env1, float r1, float lfo1, float env2, float r2, float lfo2) {
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    targets(env1, lfo1, env2, lfo2);
}

void XtCosmDual::targets(float env1, float lfo1, float env2, float lfo2) {
    tgt1 = xtTvfCutoff(blk.cut1, blk.env1, env1, blk.lfo1, lfo1, blk.q1);
    tgt2 = xtTvfCutoff(blk.cut2, blk.env2, env2, blk.lfo2, lfo2, blk.q2);
}

void XtCosmDual::process(float* lr, bool stereo) {
    const float d1 = mul(sub(tgt1, cur1), rate1), d2 = mul(sub(tgt2, cur2), rate2);
    const float c10 = cur1, c20 = cur2;
    if (blk.mode >= 0 && blk.mode <= 2)
        for (int ch = 0; ch < passes(stereo); ++ch) {
            cur1 = c10; cur2 = c20;
            dual({ lr, ch, stereo }, s + 14 * ch, cur1, cur2, d1, d2, blk.q1, blk.q2, blk.mode);
        }
}

XtTbBlock xtTbBlock(const XtTbParams& p, int key, float velA, float velB) {
    auto cut = [](int c) { return add(div(flt(clampi((int16_t)c, 0, 127)), 127.0f), 0.0f); };
    auto kf = [](int k) { return add(div(mul(flt(clampi((int16_t)(k * 10), -200, 200) + 200), 4.0f), 400.0f), -2.0f); };
    XtTbBlock b;
    b.gain = mul(div(flt(T.gain[clampi((int16_t)p.gain, 0, 127)]), 32768.0f), 2.0f);
    b.lcut = cut(p.lpfCutoff);
    b.lkf = kf(p.lpfKf);
    b.q = cut(p.q);
    b.qf = add(div(mul(flt(clampi((int16_t)p.qFollow, -63, 63) + 63), 2.0f), 126.0f), -1.0f);
    b.hcut = cut(p.hpfCutoff);
    b.hkf = kf(p.hpfKf);
    b.lenv = envDepth(velA, p.lpfEnv);
    b.llfo = sq63(clampi((int16_t)p.lpfLfo, -63, 63));
    b.henv = envDepth(velB, p.hpfEnv);
    b.hlfo = sq63((int16_t)p.hpfLfo);
    b.key = key;
    return b;
}

void XtCosmTb::noteOn(const XtTbBlock& b, float env1, float lfo1, float env2, float lfo2) {
    setBlock(b, env1, lfo1, env2, lfo2);
    for (int i = 0; i < 7; ++i) c[i] = div(t[i], K(0x3c23d709));      // 0x894fbd20: the targets / 0.01
    for (float& x : s) x = 0.0f;
    for (int i = 0; i < 6; ++i) h[i] = 0.0f;           // h[6], h[7] (D+0x8c, +0x90) are past what the note-on clears
}

void XtCosmTb::setBlock(const XtTbBlock& b, float env1, float lfo1, float env2, float lfo2) {
    blk = b;
    targets(env1, lfo1, env2, lfo2);
}

void XtCosmTb::update(float env1, float lfo1, float env2, float lfo2) { targets(env1, lfo1, env2, lfo2); }

void XtCosmTb::targets(float env1, float lfo1, float env2, float lfo2) {
    constexpr float kG64 = K(0x405121fe), kG68 = K(0xbd7df3b8), kG6c = K(0x40651b9a), kG70 = K(0x3fac1e79);   // set by 0x894fc4c0
    const float k01 = K(0x3c23d709);                   // 0.01
    // the LPF: P(c) = ((−1.161c + 2.1096)c − 0.1344)c − 0.1, the modulation
    // m = LFO·depth + Env·depth (scaled) + 0.647
    const float cc = blk.lcut;
    float p = fmac(cc, K(0xbf949ba5), K(0x400703af));
    p = fmac(p, cc, K(0xbe09a026));
    p = fmac(p, cc, K(0xbdcccccd));
    const float base = fmac(kG64, p, kG68);
    float m = mul(add(mul(lfo1, kG70), 0.0f), mul(blk.llfo, kG6c));
    m = fmac(add(mul(blk.lenv, kG6c), 0.0f), add(mul(env1, kG70), 0.0f), m);
    m = add(m, K(0x3f25acee));
    float e = exp2t(mul(add(base, m), 0.5f));
    float fc = mul(mul(e, e), 278.0f);
    const float oct = div(add(flt(blk.key), -60.0f), 24.0f);
    e = exp2t(mul(oct, blk.lkf));
    fc = mul(fc, mul(e, e));
    bool scale;
    if (fc > 20000.0f) { fc = 20000.0f; scale = true; }
    else if (1.0f > fc) { fc = 1.0f; scale = false; }
    else scale = fc > 3700.0f;
    float q = fmac(mul(blk.qf, m), K(0x3e4ccccd), blk.q);
    q = mul(mul(q, add(div(p, 3.5f), K(0x3f333333))), K(0x40fccccc));
    if (0.0f > q) q = 0.0f;
    else if (q > K(0x40fccccc)) q = K(0x40fccccc);
    if (scale) q = mul(q, fmac(fc, K(0xb7d0359e), K(0x3f8b9e53)));
    const float w = div(mul(fc, K(0x40714637)), 44100.0f);
    const float r = div(add(w, -2.0f), add(w, 2.0f));
    t[0] = mul(div(add(r, 1.0f), K(0x3fa66665)), k01);
    t[1] = mul(t[0], K(0x3e999999));
    t[2] = mul(-r, k01);
    t[3] = mul(q, k01);
    // the HPF: 2^(13·(c + mods)) Hz, keyfollowed
    float y = fmac(blk.henv, env2, blk.hcut);
    y = fmac(blk.hlfo, lfo2, y);
    y = mul(y, 13.0f);
    float hf;
    if (0.0f > y) hf = 1.0f;
    else if (y > 14.0f) hf = 10000.0f;
    else { e = exp2t(mul(y, 0.5f)); hf = mul(e, e); }
    e = exp2t(mul(oct, blk.hkf));
    hf = mul(hf, mul(e, e));
    if (!(10000.0f > hf)) hf = 10000.0f;
    if (hf > 1.0f) {
        const float w2 = div(mul(hf, K(0x40c90fda)), 44100.0f);
        t[4] = mul(div(2.0f, add(w2, 2.0f)), k01);
        t[5] = mul(div(sub(2.0f, w2), add(w2, 2.0f)), k01);
    } else {
        t[4] = t[5] = k01;
    }
    t[6] = mul(blk.gain, k01);
}

void XtCosmTb::process(float* lr, bool stereo) {
    constexpr float k99 = K(0x3f7d70a3);
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const S = s + 4 * ch;
        float* const H = h + 4 * ch;
        float c0 = c[0], c1 = c[1], c2 = c[2], q = c[3], h0c = c[4], h1c = c[5], g = c[6];
        float s0 = S[0], s1 = S[1], s2 = S[2], s3 = S[3], h0 = H[0], h1 = H[1], h2 = H[2], h3 = H[3];
        for (int i = 0; i < 32; ++i) {
            const float x = X.in(i);
            // the LPF: three bilinear one-poles, y = c0·in + c1·in' + c2·y',
            // the input less Q × the third's last output
            const float u = add(-mul(q, s3), x);
            const float y1 = fipr(q, c1, c2, c0, 0.0f, s0, s1, u);
            const float y2 = fipr(q, c1, c2, c0, 0.0f, s1, s2, y1);
            const float y3 = fipr(q, c1, c2, c0, 0.0f, s2, s3, y2);
            c0 = add(mul(c0, k99), t[0]);
            s1 = y1; s2 = y2; s3 = y3;
            const float qy = mul(y3, q);
            c1 = add(mul(c1, k99), t[1]);
            s0 = sub(x, qy);
            const float lp = add(qy, y3);
            c2 = add(mul(c2, k99), t[2]);
            q = add(mul(q, k99), t[3]);
            // the HPF: two one-poles, y = c0·(in − in') + c1·y'; then the gain
            const float hp1 = fipr(h0c, -h0c, 0.0f, h1c, lp, h0, g, h1);
            h0 = lp; h1 = hp1;
            const float hp2 = fipr(h0c, -h0c, 0.0f, h1c, hp1, h2, 0.0f, h3);
            h0c = add(mul(h0c, k99), t[4]);
            h2 = hp1; h3 = hp2;
            const float out = mul(hp2, g);
            h1c = add(mul(h1c, k99), t[5]);
            X.out(i, out);
            g = add(mul(g, k99), t[6]);
        }
        if (ch == passes(stereo) - 1) { c[0] = c0; c[1] = c1; c[2] = c2; c[3] = q; c[4] = h0c; c[5] = h1c; c[6] = g; }
        S[0] = s0; S[1] = s1; S[2] = s2; S[3] = s3; H[0] = h0; H[1] = h1; H[2] = h2; H[3] = h3;
    }
}

XtCombBlock xtCombBlock(const XtCombParams& p, float velA, float velB) {
    XtCombBlock b;
    b.octave = (int8_t)p.octave;
    b.detune = flt(clampi((int16_t)p.detune, -100, 100));
    b.detuneLfo = sq63(clampi((int16_t)p.detuneLfo, -63, 63));
    b.detuneEnv = envDepth(velB, p.detuneEnv);
    b.tone = add(div(mul(flt(clampi((int16_t)p.tone, 0, 127)), 2.0f), 127.0f), -1.0f);
    b.toneLfo = sq63(clampi((int16_t)p.toneLfo, -63, 63));
    b.toneEnv = envDepth(velA, p.toneEnv);
    return b;
}

void XtCosmSection::update(float pitch, float a, float aRate, float b, float bRate, float lfo) {
    if (type == 2) dual.update(a, aRate, lfo, b, bRate, lfo);
    else if (type == 3) tb.update(a, lfo, b, lfo);
    else if (type == 4) comb.update(pitch, b, bRate, lfo, a, aRate, lfo);
    else if (type == 7) res.update(a, aRate, lfo, b, bRate, lfo);
    else if (type == 8) fs.update(a, aRate, lfo, b, bRate, lfo);
    else if (type == 9) lofi.update(a, aRate, lfo, b, bRate, lfo);
    else if (type == 12) ws.update(a, aRate, lfo, b, bRate, lfo);
    else if (type == 13) od.update(a, aRate, lfo, b, bRate, lfo);
    else if (type == 14) amp.update(a, aRate, lfo);
    else if (type >= 10) ;                // the Compressor, Limiter and Speaker Simulator have no update
    else if (type >= 5) sbf.update(pitch, b, bRate, lfo, a, aRate, lfo);
    else tvf.update(b, bRate, lfo, a, aRate, lfo);
}

void XtCosmSection::wordsNow(float& w8c, float& w90) const {
    w8c = word8c; w90 = word90;
    if (type == 1) w90 = tvf.qOwnSlewed();
    else if (type == 2) w90 = dual.startQ1();
    else if (type == 3) { w8c = tb.hpState()[6]; w90 = tb.hpState()[7]; }
    else if (type == 5 || type == 6) { w8c = sbf.gain(); w90 = sbf.slews()[0]; }
    else if (type == 10) { w8c = comp.slews()[0]; w90 = comp.slews()[1]; }
    else if (type == 11) { w8c = lim.slope(); w90 = lim.gain(); }
    else if (type == 12) w8c = ws.gain();
    else if (type == 13) w8c = od.gain();
    else if (type == 14) { w8c = amp.slews()[0]; w90 = amp.slews()[1]; }
}

void XtCosmSection::process(float* lr, float scale, const float* past) {
    if (type == 2) dual.process(lr, stereo);
    else if (type == 3) tb.process(lr, stereo);
    else if (type == 4) comb.process(lr, stereo);
    else if (type == 7) res.process(lr, stereo);
    else if (type == 8) fs.process(lr, stereo);
    else if (type == 9) lofi.process(lr, scale, stereo);
    else if (type == 10) comp.process(lr, scale, stereo);
    else if (type == 11) lim.process(lr, scale, stereo);
    else if (type == 12) ws.process(lr, scale, stereo);
    else if (type == 13) od.process(lr, scale, stereo);
    else if (type == 14) amp.process(lr, scale, stereo);
    else if (type == 15) spk.process(lr, stereo);
    else if (type >= 5) sbf.process(lr, scale, stereo, past);
    else tvf.process(lr, scale, stereo);
}

float xtCosmRootHz(int originalPitch, bool robot, float offset, float detune) {
    if (robot) return 440.0f;
    // 0x894f21c0: (P·100 − offset + detune)/1200 − 5.75 (as stored), exp2, × 44000 × 0.01
    float x = sub(mul(flt(originalPitch), 100.0f), offset);
    x = add(x, detune);
    x = fmac(x, K(0x3a5a740d), K(0xc0b7ffff));
    return mul(mul(exp2t(x), 44000.0f), K(0x3c23d709));
}

XtCosmComb::XtCosmComb() : buf(kCombLen + 1, 0.0f), bufR(kCombLen + 1, 0.0f) {}

float XtCosmComb::delayFrom(float d, float env1, float lfo1) const {
    float x = fmac(blk.detuneEnv, env1, d);
    x = fmac(blk.detuneLfo, lfo1, x);
    x = mul(mul(x, T.oct[clampi(blk.octave, 0, 4)]), 44100.0f);
    return clampf(div(x, mul(root, pitch)), 0.0f, 3267.0f);
}

void XtCosmComb::newTarget(float d) {
    if (1.0f > prog || d == nDly) return;              // only after a crossfade, and only a new delay
    nDly = d;
    nFrac = fracOf(d);
    prog = 0.0f;
}

void XtCosmComb::noteOn(const XtCombBlock& b, float p, float r, float env1Start, float env1Out, float r1, float lfo1,
                        float env2Start, float env2Out, float r2, float lfo2) {
    pitch = p; root = r;
    w = kCombLen - 1;                                  // 0xcc2
    dcy[0] = dcy[1] = 0.0f;
    for (float& x : buf) x = 0.0f;
    for (float& x : bufR) x = 0.0f;
    blk = b;
    dly = delayFrom(sub(1.0f, mul(b.detune, K(0x39da7419))), env1Start, lfo1);
    tn = clampf(fmac(b.toneLfo, lfo2, fmac(b.toneEnv, env2Start, b.tone)), -1.0f, 1.0f);
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    setBlock(b, env1Out, lfo1, env2Out, lfo2);
    nDly = dly;                                        // 0x894ee300: settled at the start delay
    frac = nFrac = fracOf(dly);
    prog = 1.0f;
    dcK = K(0x3acb4aec);                               // 0.001551
}

void XtCosmComb::setBlock(const XtCombBlock& b, float env1, float lfo1, float env2, float lfo2) {
    blk = b;
    det = sub(1.0f, mul(b.detune, K(0x39da7419)));
    const float d = delayFrom(det, env1, lfo1);
    tnTgt = clampf(fmac(b.toneLfo, lfo2, fmac(b.toneEnv, env2, b.tone)), -1.0f, 1.0f);
    newTarget(d);
}

void XtCosmComb::update(float p, float env1, float r1, float lfo1, float env2, float r2, float lfo2) {
    pitch = p;
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    tnTgt = clampf(fmac(blk.toneLfo, lfo2, fmac(blk.toneEnv, env2, blk.tone)), -1.0f, 1.0f);
    if (1.0f > prog) return;
    newTarget(delayFrom(sub(1.0f, mul(det, K(0x39da7419))), env1, lfo1));   // +0x2c read as Detune
}

void XtCosmComb::process(float* lr, bool stereo) {
    const float d2 = mul(sub(tnTgt, tn), rate2);
    const int r13 = ftrc(dly), r14 = ftrc(nDly);
    const float tn0 = tn, p0 = prog, dly0 = dly;
    const int w0 = w;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float c = tn0, y = dcy[ch], p = p0, f = frac;
        w = w0; dly = dly0;
        float* const B = (ch ? bufR : buf).data() + 1;     // B[−1] is the guard word; R's buffer is D+0x10
        for (int i = 0; i < 32; ++i) {
            if (++w >= kCombLen) w = 0;
            if (i == 0) c = add(c, d2);                    // the step meant for every 4th sample runs once
            const float x = X.in(i);
            const float e = sub(x, y);
            y = fmac(e, dcK, y);
            int a = w - r13, b = a - 1, n = w - r14, m = n - 1;
            if (a < 0) a += kCombLen;
            if (b < 0) b += kCombLen;                      // once: w = 0 at the longest delay leaves −1
            if (n < 0) n += kCombLen;
            if (m < 0) m += kCombLen;
            const float g = sub(1.0f, f);
            const float ra = add(mul(B[a], g), mul(B[b], f));
            const float rb = add(mul(B[n], g), mul(B[m], f));
            const float s2 = add(mul(ra, sub(1.0f, p)), mul(rb, p));
            B[w] = e;
            X.out(i, add(mul(s2, c), e));
            p = add(p, K(0x3b03126e));                     // 0.002
            if (p > 1.0f) { p = 1.0f; dly = nDly; f = nFrac; }
        }
        tn = c; dcy[ch] = y; prog = p;                     // the fraction is not kept
    }
}

// ── The Side Band Filters ──

namespace {

// x² by the firmware's powf (0x894dc540), KF −20…+20
float keySquare(int kf, int key, float x) {
    if (T.keySqOk && kf >= -20 && kf <= 20 && key >= 0 && key < 128) return T.keySq[kf + 20][key];
    return (float)((double)x * (double)x);
}

// The LPF with its keyfollow (0x894dc540): Cutoff/2/127 + ½, ± ln 2 · x²/4
// by the sign of x = (key − 60)·KF·10/100/12, within ½…1
float sbfLpf(int cutoff, int kf, int key) {
    const float x = div(div(mul(flt((int16_t)(key - 60)), flt((int16_t)(kf * 10))), 100.0f), 12.0f);
    float y = add(div(mul(flt(clampi((int16_t)cutoff, 0, 127)), 0.5f), 127.0f), 0.5f);
    const float d = mul(mul(keySquare(kf, key, x), K(0x3f317219)), 0.25f);       // × the firmware's logf(2)
    y = 0.0f > x ? sub(y, d) : add(y, d);
    if (y > 1.0f) return 1.0f;
    return 0.5f > y ? 0.5f : y;
}

// The Width with its keyfollow (0x894dc5f0; the Frequency Shifter's Depth,
// 0x894dc7a0, is the same): (Width/127 + 0)·2^(KF·10·(key − 60)/1200), within 0…1
float sbfWidth(int width, int kf, int key) {
    const float y = mul(xtOscTimeKeyScale((int16_t)(kf * 10), key), add(div(flt(clampi((int16_t)width, 0, 127)), 127.0f), 0.0f));
    return y > 1.0f ? 1.0f : (0.0f > y ? 0.0f : y);
}

// 0x89501910: below 1, 1; otherwise halved until under 3267
float foldDelay(float x) {
    if (1.0f > x) return 1.0f;
    if (!(x < 3.0e38f)) return 1.0f;                   // ∞ or NaN: the XT would halve for ever (never met)
    while (!(3267.0f > x)) x = mul(x, 0.5f);
    return x;
}

constexpr float kSlow = K(0x3a83126e), kSlew = K(0x3dcccccc), kStep = K(0x3c4ccccc), kFade = K(0x3bf83e0f);   // 0.001, 0.1, 0.0125, 1/132

} // namespace

void xtCosmSetKeySquares(const float* t) {
    for (int i = 0; i < 41; ++i)
        for (int k = 0; k < 128; ++k) T.keySq[i][k] = t[i * 128 + k];
    T.keySqOk = true;
}

XtSbfBlock xtSbfBlock(const XtSbfParams& p, int key, float velA, float velB) {
    XtSbfBlock b;
    b.second = p.second;
    b.octave = (int8_t)p.octave;
    if (p.second) {
        b.q = add(div(mul(flt(clampi((int16_t)p.q, 0, 127)), 0.96875f), 127.0f), -1.0f);
    } else {
        b.hpf = add(div(-flt(clampi((int16_t)p.hpf, 0, 127)), 127.0f), 0.0f);
        b.subDetune = flt(clampi((int16_t)p.subDetune, -100, 100));
    }
    b.lpf = sbfLpf(p.lpf, p.lpfKf, key);
    b.detune = flt(clampi((int16_t)p.detune, -100, 100));
    b.detuneLfo = sq63(clampi((int16_t)p.detuneLfo, -63, 63));
    b.detuneOwn = sq63((int16_t)p.detuneOwn);
    b.detuneEnv = envDepth(velB, p.detuneEnv);
    b.width = sbfWidth(p.width, p.widthKf, key);
    b.widthLfo = sq63(clampi((int16_t)p.widthLfo, -63, 63));
    b.widthOwn = sq63((int16_t)p.widthOwn);
    b.widthEnv = envDepth(velA, p.widthEnv);
    return b;
}

XtCosmSbf::XtCosmSbf() : buf1(kCombLen, 0.0f), buf2(kGuard + kCombLen, 0.0f), buf3(kCombLen, 0.0f), buf4(kGuard + kCombLen, 0.0f) {}

void XtCosmSbf::noteOn(const XtSbfBlock& b, float p, float r, float env1Start, float env1Out, float r1, float lfo1,
                       float env2Start, float env2Out, float r2, float lfo2) {
    pitch = p; root = r;
    for (float& x : s) x = 0.0f;                       // 0x894edf70 clears D+0x1c…0x88
    dcy[0] = dcy[1] = 0.0f;
    w = kCombLen - 1;                                  // 0xcc2
    std::fill(buf1.begin(), buf1.end(), 0.0f);
    std::fill(buf2.begin(), buf2.end(), 0.0f);
    std::fill(buf3.begin(), buf3.end(), 0.0f);
    std::fill(buf4.begin(), buf4.end(), 0.0f);
    // the start values (0x894ec5f0, 0x894ec6b0)
    float d = fmac(b.detuneEnv, env1Start, sub(1.0f, mul(b.detune, K(0x39da7419))));
    d = mul(mul(fmac(b.detuneLfo, lfo1, d), T.oct[clampi(b.octave, 0, 4)]), 44100.0f);
    dly = clampf(div(d, mul(root, pitch)), 0.0f, 3267.0f);
    wid = clampf(fmac(b.widthLfo, lfo2, fmac(b.widthEnv, env2Start, b.width)), 0.0f, b.second ? K(0x3f733333) : 1.0f);
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    setBlock(b, env1Out, lfo1, env2Out, lfo2);
    // 0x894ee1a0, 0x894ee260
    sl[0] = b.second ? b.q : hpfH;
    sl[1] = b.lpf;
    if (!b.second) sl[2] = subR;
    lev = 0.0f;
    sl[3] = b.detuneOwn;
    sl[4] = b.widthOwn;
    gn = fmac(widT, widT, sub(2.0f, mul(0.0f > widT ? -widT : widT, 2.0f)));   // the unclamped target
    nDly = dly;
    fr[0] = fracOf(dly);
    if (!b.second) fr[1] = fracOf(mul(dly, sl[2]));
    prog = 1.0f;
    dcK = K(0x3acb4aec);                               // 0.001551
}

void XtCosmSbf::setBlock(const XtSbfBlock& b, float env1, float lfo1, float env2, float lfo2) {
    blk = b;
    detR = sub(1.0f, mul(b.detune, K(0x39da7419)));
    if (!b.second) {
        subR = sub(1.0f, mul(b.subDetune, K(0x39da7419)));
        hpfH = mul(b.hpf, 0.5f);
    }
    oct = T.oct[clampi(b.octave, 0, 4)];
    detT = fmac(b.detuneLfo, lfo1, fmac(b.detuneEnv, env1, detR));
    widT = fmac(b.widthLfo, lfo2, fmac(b.widthEnv, env2, b.width));
}

void XtCosmSbf::update(float p, float env1, float r1, float lfo1, float env2, float r2, float lfo2) {
    pitch = p;
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    detT = fmac(blk.detuneLfo, lfo1, fmac(blk.detuneEnv, env1, detR));
    widT = fmac(blk.widthLfo, lfo2, fmac(blk.widthEnv, env2, blk.width));
}

void XtCosmSbf::process(float* lr, float scale, bool stereo, const float* past) {
    // the follower (0x895017e0): Σ|L|, every eighth frame twice; stereo 0x89501850
    float sum = 0.0f;
    if (stereo) sum = sumBoth(lr, past);
    else for (int i = 0; i < 32; ++i) {
        const float a = lr[2 * i] < 0.0f ? -lr[2 * i] : lr[2 * i];
        sum = add(sum, a);
        if ((i & 7) == 7) sum = add(sum, a);
    }
    lev = fmac(sub(mul(mul(sum, scale), K(0x2e7fffff)), lev), kSlow, lev);
    sl[3] = fmac(kSlew, sub(blk.detuneOwn, sl[3]), sl[3]);
    sl[4] = fmac(kSlew, sub(blk.widthOwn, sl[4]), sl[4]);
    const float wt = clampf(add(widT, mul(sl[4], lev)), 0.0f, blk.second ? K(0x3f733333) : 1.0f);
    const float step = mul(sub(wt, wid), rate2);
    float gt = 0.0f;                                   // × the block's 1.0
    if (wt != 0.0f) {
        const float a = sub(1.0f, 0.0f > wt ? -wt : wt);
        gt = add(add(a, a), mul(wt, wt));
    }
    // a new delay only once the last crossfade has finished
    float cur = dly, nd = nDly, p = prog;
    if (!(1.0f > p)) {
        const float x = div(oct, mul(root, pitch));
        const float d = foldDelay(mul(mul(44100.0f, add(detT, mul(lev, sl[3]))), x));
        if (d != cur) { p = 0.0f; nd = d; }
    }
    nDly = nd;
    sl[0] = fmac(kSlew, sub(blk.second ? blk.q : hpfH, sl[0]), sl[0]);
    sl[1] = fmac(kSlew, sub(blk.lpf, sl[1]), sl[1]);
    if (!blk.second) sl[2] = fmac(kSlew, sub(subR, sl[2]), sl[2]);
    const float hs = sl[0], ls = sl[1], g1 = sub(1.0f, fr[0]), lsI = sub(1.0f, ls);
    const float gn0 = gn, wid0 = wid, p0 = p, cur0 = cur;
    const int w0 = w;
    auto back = [&](int d) { const int j = w - d; return j < 0 ? j + kCombLen : j; };
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float gc = gn0, wd = wid0, y = dcy[ch];
        p = p0; cur = cur0; w = w0;
        float* const st = s + 14 * ch;
        float* const B1 = (ch ? buf3 : buf1).data();       // D+8, R's D+0x10
        float* const B2 = (ch ? buf4 : buf2).data() + kGuard;   // D+0xc, R's D+0x14; line 2 may read up to 136 before it (1st)
        if (!blk.second) {                                 // 0x89500640
            const float g2 = sub(1.0f, fr[1]), sub2 = sl[2];
            int ra = ftrc(cur), rb = ftrc(mul(cur, sub2)), rc = ftrc(nd), rd = ftrc(mul(nd, sub2));
            float a1 = st[0], h1 = st[1], a2 = st[2], h2 = st[3], l1 = st[4], l2 = st[5];
            for (int i = 0; i < 32; ++i) {
                if ((i & 3) == 0) { wd = add(wd, step); gc = fmac(kStep, sub(gt, gc), gc); }
                if (++w >= kCombLen) w = 0;
                const float e = sub(X.in(i), y);
                y = add(y, mul(e, dcK));
                const float q = sub(1.0f, p);
                // line 1: taps → LPF → allpass, then the Width and the HPF
                l1 = add(mul(l1, lsI), mul(add(mul(B1[back(rc)], p), mul(q, B1[back(ra)])), ls));
                float t = sub(l1, mul(g1, a1));
                const float o1 = add(mul(g1, t), a1);
                a1 = t;
                float v = mul(sub(e, o1), wd);
                const float y1 = add(add(mul(h1, hs), mul(add(1.0f, hs), v)), o1);
                h1 = v;
                B1[w] = y1;
                // line 2, at the delay × the Sub Detune factor
                l2 = add(mul(l2, lsI), mul(add(mul(B2[back(rd)], p), mul(q, B2[back(rb)])), ls));
                t = sub(l2, mul(g2, a2));
                const float o2 = add(mul(g2, t), a2);
                a2 = t;
                v = mul(sub(e, o2), wd);
                const float y2 = add(add(mul(h2, hs), mul(add(1.0f, hs), v)), o2);
                h2 = v;
                B2[w] = y2;
                X.out(i, mul(add(y2, y1), gc));
                p = add(p, kFade);
                if (p > 1.0f) { p = 1.0f; cur = nd; ra = rc; rb = rd; }
            }
            st[0] = a1; st[1] = h1; st[2] = a2; st[3] = h2; st[4] = l1; st[5] = l2;
        } else {                                           // 0x89500d40
            int ra = ftrc(cur), rc = ftrc(nd);
            float lb = st[0], ab = st[1], la = st[2], aa = st[3];
            for (int i = 0; i < 32; ++i) {
                if ((i & 3) == 0) { gc = fmac(kStep, sub(gt, gc), gc); wd = add(wd, step); }
                if (++w >= kCombLen) w = 0;
                const float e = sub(X.in(i), y);
                y = add(y, mul(e, dcK));
                const int ia = back(ra), ib = back(rc);
                const float q = sub(1.0f, p);
                // A: buffer 2's taps → allpass → LPF; B: buffer 1's
                float t = sub(add(mul(B2[ib], p), mul(B2[ia], q)), mul(g1, aa));
                const float oa = add(mul(g1, t), aa);
                aa = t;
                la = add(mul(la, lsI), mul(oa, ls));
                t = sub(add(mul(B1[ib], p), mul(q, B1[ia])), mul(g1, ab));
                const float ob = add(mul(g1, t), ab);
                ab = t;
                lb = add(mul(lb, lsI), mul(ob, ls));
                const float ya = add(la, mul(lb, wd));
                B2[w] = ya;
                B1[w] = add(mul(add(mul(lb, hs), sub(e, ya)), wd), lb);
                X.out(i, mul(ya, ch ? gn0 : gc));          // the stereo routine's R keeps the block's first gain (its register is copied once)
                p = add(p, kFade);
                if (p > 1.0f) { p = 1.0f; cur = nd; ra = rc; }
            }
            st[0] = lb; st[1] = ab; st[2] = la; st[3] = aa;
        }
        gn = gc; wid = wd; dcy[ch] = y; dly = cur; prog = p;
    }
}


// ── The Resonator ──

namespace {

// 0x89532ea8: the exponent field moved by e; 0 below, ∞ above
float fwLdexpf(float x, int e) {
    const uint32_t u = std::bit_cast<uint32_t>(x), sgn = u & 0x80000000u;
    const int ef = (int)((u >> 23) & 0xff);
    if (ef == 255) return (u & 0x7fffffu) ? K(0x7fc00001) : x;
    if (ef == 0) return std::bit_cast<float>(sgn);
    const int ne = ef + e;
    if (ne > 0 && ne < 255) return std::bit_cast<float>(sgn | (uint32_t)ne << 23 | (u & 0x7fffffu));
    return std::bit_cast<float>(e < 0 ? sgn : sgn | 0x7f800000u);
}

// The Size curve (0x894dc700)
float resSize(int size, int kf, int key) {
    const float x = div(div(mul(flt((int16_t)(key - 60)), flt((int16_t)(kf * 10))), 100.0f), 12.0f);
    float y = div(mul(x, K(0x3f317219)), K(0x3fcccccc));                        // × the firmware's logf(2) / 1.6
    y = add(add(y, div(mul(flt(clampi((int16_t)size, 0, 127)), 2.0f), 127.0f)), -1.0f);
    if (y > 1.0f) return 1.0f;
    return -1.0f > y ? -1.0f : y;
}

} // namespace

float xtCosmExpf(float x) {
    const uint32_t u = std::bit_cast<uint32_t>(x);
    if (x != x) return K(0x7fc00001);
    if (x == 0.0f) return 1.0f;
    if ((int)((u >> 23) & 0xff) - 127 >= 15) return (u & 0x80000000u) ? 0.0f : K(0x7f800000);
    const float y = mul(x, K(0x3fb8aa3b));                                        // log2 e
    const uint32_t yu = std::bit_cast<uint32_t>(y);
    float n = (yu & 0x7f800000u) < 0x4b000000u ? flt(ftrc(y)) : y;
    n = std::bit_cast<float>(std::bit_cast<uint32_t>(n) | (yu & 0x80000000u));    // −0 for y in (−1, 0)
    float f = sub(y, n);
    int e = ftrc(n);
    const uint32_t fu = std::bit_cast<uint32_t>(f);
    if ((int)((fu >> 23) & 0xff) - 127 >= -1) {                                  // |f| ≥ ½: one step toward f
        if (fu & 0x80000000u) { e -= 1; f = add(f, 1.0f); }
        else { e += 1; f = add(f, -1.0f); }
    }
    const float t = mul(f, K(0x3f317218));                                        // ln 2
    float p = T.expP[0], q = T.expQ[0];
    for (int i = 1; i < 7; ++i) p = fmac(p, t, T.expP[i]);
    for (int i = 1; i < 7; ++i) q = fmac(q, t, T.expQ[i]);
    return fwLdexpf(div(p, q), e);
}

XtResBlock xtResBlock(const XtResParams& p, int key, float velA, float velB) {
    XtResBlock b;
    b.type = (int8_t)p.type;
    b.size = resSize(p.size, p.sizeKf, key);
    b.sizeEnv = envDepth(velA, p.sizeEnv);
    b.sizeLfo = sq63(clampi((int16_t)p.sizeLfo, -63, 63));
    b.balance = add(div(flt(clampi((int16_t)p.balance, 0, 100)), 100.0f), 0.0f);
    b.balanceEnv = envDepth(velB, p.balanceEnv);
    b.balanceLfo = sq63(clampi((int16_t)p.balanceLfo, -63, 63));
    return b;
}

float XtCosmRes::sizeOf(float env, float lfo) const {
    return xtCosmExpf(mul(clampf(fmac(blk.sizeLfo, lfo, fmac(blk.sizeEnv, env, blk.size)), -1.0f, 1.0f), K(0x3fcccccd)));
}

float XtCosmRes::balanceOf(float env, float lfo) const {
    return clampf(fmac(blk.balanceLfo, lfo, fmac(blk.balanceEnv, env, blk.balance)), 0.0f, 1.0f);
}

void XtCosmRes::noteOn(const XtResBlock& b, float env1Start, float env1Out, float r1, float lfo1,
                       float env2Start, float env2Out, float r2, float lfo2) {
    for (float& x : s) x = 0.0f;                       // 0x894edf70 clears D+0x1c…0x88
    blk = b;
    sz = sizeOf(env1Start, lfo1);                      // 0x894ec580
    bal = balanceOf(env2Start, lfo2);
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    setBlock(b, env1Out, lfo1, env2Out, lfo2);
}

void XtCosmRes::setBlock(const XtResBlock& b, float env1, float lfo1, float env2, float lfo2) {
    blk = b;
    szT = sizeOf(env1, lfo1);
    balT = balanceOf(env2, lfo2);
}

void XtCosmRes::update(float env1, float r1, float lfo1, float env2, float r2, float lfo2) {
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    szT = sizeOf(env1, lfo1);
    balT = balanceOf(env2, lfo2);
}

void XtCosmRes::process(float* lr, bool stereo) {
    const float* const C = T.res[clampi(blk.type, 0, 2)];
    const float d1 = mul(sub(szT, sz), rate1), d2 = mul(sub(balT, bal), rate2);
    float c[6];
    const float sz0 = sz, bal0 = bal;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const st = s + 14 * ch;
        sz = sz0; bal = bal0;
        for (int i = 0; i < 32; ++i) {
            if ((i & 3) == 0) {                            // before every fourth sample
                sz = add(sz, d1);
                bal = add(bal, d2);
                for (int j = 0; j < 6; ++j) c[j] = mul(C[3 * j], sz);
            }
            const float x = X.in(i);
            for (int j = 0; j < 6; ++j) {
                float& a = st[2 * j];
                float& b = st[2 * j + 1];
                b = fmac(c[j], a, b);
                const float t = sub(fmac(C[3 * j + 1], a, x), b);
                a = fmac(c[j], t, a);
            }
            const float dry = mul(sub(1.0f, bal), x);
            float w = mul(C[2], st[0]);
            for (int j = 1; j < 6; ++j) w = fmac(C[3 * j + 2], st[2 * j], w);
            X.out(i, add(mul(w, bal), dry));
        }
    }
}


// ── The Frequency Shifter ──

XtFsBlock xtFsBlock(const XtFsParams& p, int key, float velA, float velB) {
    XtFsBlock b;
    b.depth = sbfWidth(p.depth, p.depthKf, key);
    b.depthEnv = envDepth(velA, p.depthEnv);
    b.depthLfo = sq63(clampi((int16_t)p.depthLfo, -63, 63));
    b.balance = add(div(flt(clampi((int16_t)p.balance, 0, 100)), 100.0f), 0.0f);
    b.balanceEnv = envDepth(velB, p.balanceEnv);
    b.balanceLfo = sq63(clampi((int16_t)p.balanceLfo, -63, 63));
    return b;
}

XtCosmFs::XtCosmFs() : buf(kLen, 0.0f), bufR(kLen, 0.0f) {}

float XtCosmFs::depthOf(float env, float lfo) const {
    const float d = clampf(fmac(blk.depthLfo, lfo, fmac(blk.depthEnv, env, blk.depth)), 0.0f, 1.0f);
    return fmac(d, K(0x3c4e703b), K(0x3a83126e));                                 // ·0.0126 + 0.001
}

float XtCosmFs::balanceOf(float env, float lfo) const {
    return clampf(fmac(blk.balanceLfo, lfo, fmac(blk.balanceEnv, env, blk.balance)), 0.0f, 1.0f);
}

void XtCosmFs::noteOn(const XtFsBlock& b, float env1Start, float env1Out, float r1, float lfo1,
                      float env2Start, float env2Out, float r2, float lfo2) {
    w = kLen;                                          // 0xcc2: the first sample goes to 0
    std::fill(buf.begin(), buf.end(), 0.0f);
    std::fill(bufR.begin(), bufR.end(), 0.0f);
    blk = b;
    dep = depthOf(env1Start, lfo1);                    // 0x894ec9f0
    bal = balanceOf(env2Start, lfo2);
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    setBlock(b, env1Out, lfo1, env2Out, lfo2);
    ph = 0.0f;                                         // 0x894ee430
}

void XtCosmFs::setBlock(const XtFsBlock& b, float env1, float lfo1, float env2, float lfo2) {
    blk = b;
    depT = depthOf(env1, lfo1);
    balT = balanceOf(env2, lfo2);
}

void XtCosmFs::update(float env1, float r1, float lfo1, float env2, float r2, float lfo2) {
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    depT = depthOf(env1, lfo1);
    balT = balanceOf(env2, lfo2);
}

void XtCosmFs::process(float* lr, bool stereo) {
    const float d1 = mul(sub(depT, dep), rate1), d2 = mul(sub(balT, bal), rate2);
    const float* const C = T.hilb;
    const float* const S = T.sine;
    const float dep0 = dep, bal0 = bal, ph0 = ph;
    const int w0 = w;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        dep = dep0; bal = bal0; ph = ph0; w = w0;
        float* const B = (ch ? bufR : buf).data();         // D+8, R's D+0x10
        auto at = [&](int k) { const int j = w + k; return B[j < 0 ? j + kLen : j]; };   // k ≤ 0 samples back
        float acc[4] = {}, inc = 0, sgn = 0;
        for (int i = 0; i < 32; ++i) {
            const int m = i & 3;
            if (m == 0) {                                  // before every fourth sample
                dep = add(dep, d1);
                bal = add(bal, d2);
                if (0.0f > dep) { inc = -dep; sgn = 1.0f; }
                else { inc = dep; sgn = -1.0f; }
            }
            if (++w >= kLen) w = 0;
            const float x = X.in(i);
            B[w] = x;
            if (m == 0) {                                  // the four outputs' terms of the samples present
                for (int a = 0; a < 4; ++a) {
                    acc[a] = 0.0f;
                    for (int j = (a + 1) / 2; j < 32; ++j) acc[a] = fmac(C[j], at(a - 2 * j - m), acc[a]);
                }
            } else {                                       // this sample's terms in the outputs still to come
                for (int a = m; a < 4; a += 2) acc[a] = fmac(C[(a - m) / 2], x, acc[a]);
            }
            int di = w - 31;
            if (di < 0) di += kLen;
            const float d = B[di];
            ph = add(ph, inc);
            if (ph > 1.0f) ph = sub(ph, 1.0f);
            const float y = mul(ph, 127.0f);
            const int k = ftrc(y);
            const float f = sub(y, flt(k)), g = sub(1.0f, f);
            const float sn = fmac(f, S[k + 1], mul(g, S[k]));
            int k2 = k + 32;
            if (k2 > 127) k2 -= 128;
            const float cs = fmac(f, S[k2 + 1], mul(g, S[k2]));
            const float v = mul(fmac(sgn, mul(d, cs), mul(acc[m], mul(2.0f, sn))), bal);
            X.out(i, add(mul(sub(1.0f, bal), x), v));
        }
    }
}


// ── Lo-Fi ──

// Lo-Fi's Filter and Wave Shape's Tone (0x894dc810, 0x894dc4b0: the same
// code): (v·0.9/127 + 0.1)·2^(KF·10·(key − 60)/1200), within 0.1…1
static float keyTone(int v, int kf, int key) {
    const float y = mul(add(div(mul(flt(clampi((int16_t)v, 0, 127)), K(0x3f666666)), 127.0f), K(0x3dcccccd)),
                        xtOscTimeKeyScale((int16_t)(kf * 10), key));
    return y > 1.0f ? 1.0f : (K(0x3dcccccd) > y ? K(0x3dcccccd) : y);
}

XtLofiBlock xtLofiBlock(const XtLofiParams& p, int key, float velA, float velB) {
    XtLofiBlock b;
    b.bitDown = (int8_t)p.bitDown;
    b.rateDown = (int8_t)p.rateDown;
    b.filter = keyTone(p.filter, p.filterKf, key);
    b.filterEnv = envDepth(velA, p.filterEnv);
    b.filterLfo = sq63(clampi((int16_t)p.filterLfo, -63, 63));
    b.balance = add(div(flt(clampi((int16_t)p.balance, 0, 100)), 100.0f), 0.0f);
    b.balanceEnv = envDepth(velB, p.balanceEnv);
    b.balanceLfo = sq63(clampi((int16_t)p.balanceLfo, -63, 63));
    return b;
}

float XtCosmLofi::filterOf(float env, float lfo) const {
    return clampf(fmac(blk.filterLfo, lfo, fmac(blk.filterEnv, env, blk.filter)), K(0x3dcccccd), 1.0f);
}

float XtCosmLofi::balanceOf(float env, float lfo) const {
    const float b = clampf(fmac(blk.balanceLfo, lfo, fmac(blk.balanceEnv, env, blk.balance)), 0.0f, 1.0f);
    return T.lofiBal[clampi(ftrc(mul(b, 127.0f)), 0, 127)];
}

void XtCosmLofi::noteOn(const XtLofiBlock& b, float env1Start, float env1Out, float r1, float lfo1,
                        float env2Start, float env2Out, float r2, float lfo2) {
    for (float& x : s) x = 0.0f;                       // 0x894edf70 clears D+0x1c…0x88
    blk = b;
    flt_ = filterOf(env1Start, lfo1);                  // 0x894eca70
    bal = balanceOf(env2Start, lfo2);
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    setBlock(b, env1Out, lfo1, env2Out, lfo2);
}

void XtCosmLofi::setBlock(const XtLofiBlock& b, float env1, float lfo1, float env2, float lfo2) {
    blk = b;
    fltT = filterOf(env1, lfo1);
    balT = balanceOf(env2, lfo2);
    const int r = clampi(b.rateDown, 0, 5), bit = clampi(b.bitDown, 0, 15);
    mask = T.lofiMask[r];
    coef = T.lofiCoef[r];
    up = T.lofiUp[bit];
    down = T.lofiDown[bit];
}

void XtCosmLofi::update(float env1, float r1, float lfo1, float env2, float r2, float lfo2) {
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    fltT = filterOf(env1, lfo1);
    balT = balanceOf(env2, lfo2);
}

void XtCosmLofi::process(float* lr, float scale, bool stereo) {
    const float d1 = mul(sub(fltT, flt_), rate1), d2 = mul(sub(balT, bal), rate2);
    const float unscale = 1.0f / scale;                // a power of 2: exact both ways
    const float flt0 = flt_, bal0 = bal;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const st = s + 14 * ch;
        flt_ = flt0; bal = bal0;
        float a1 = st[0], b1 = st[1], a2 = st[2], b2 = st[3], a3 = st[4], b3 = st[5], hold = 0;
        for (int i = 0; i < 32; ++i) {
            if ((i & 3) == 0) {                            // before every fourth sample
                flt_ = add(flt_, d1);
                bal = add(bal, d2);
            }
            const float x = mul(X.in(i), scale);
            b1 = fmac(coef, a1, b1);
            a1 = fmac(coef, sub(sub(x, b1), a1), a1);
            b2 = fmac(coef, a2, b2);
            a2 = fmac(coef, sub(sub(b1, b2), a2), a2);
            if (((i & ~3) & mask) == 0) hold = b2;         // the count steps by 4 a group
            const int q = ftrc(mul(mul(hold, down), K(0x38000000)));
            b3 = fmac(flt_, a3, b3);
            a3 = fmac(flt_, sub(sub(mul(mul(flt(q), up), 32768.0f), b3), a3), a3);
            X.out(i, mul(fmac(bal, b3, mul(sub(1.0f, bal), x)), unscale));
        }
        st[0] = a1; st[1] = b1; st[2] = a2; st[3] = b2; st[4] = a3; st[5] = b3;
    }
}


// ── Wave Shape ──

XtWsBlock xtWsBlock(const XtWsParams& p, int key, float velA, float velB) {
    XtWsBlock b;
    b.type = (int8_t)p.type;
    b.level = div(flt(T.gain[clampi((int16_t)p.level, 0, 127)]), 32768.0f);       // not clamped in rom.2: 0…127 as stored
    b.drive = div(flt(T.gain[clampi((int16_t)p.drive, 0, 127)]), 32768.0f);
    b.driveLfo = sq63(clampi((int16_t)p.driveLfo, -63, 63));
    b.driveEnv = envDepth(velA, p.driveEnv);
    b.tone = keyTone(p.tone, p.toneKf, key);
    b.toneLfo = sq63(clampi((int16_t)p.toneLfo, -63, 63));
    b.toneEnv = envDepth(velB, p.toneEnv);
    return b;
}

float XtCosmWs::driveOf(float env, float lfo) const {
    return clampf(fmac(blk.driveLfo, lfo, fmac(blk.driveEnv, env, blk.drive)), 0.0f, 1.0f);
}

float XtCosmWs::toneOf(float env, float lfo) const {
    const float t = clampf(fmac(blk.toneLfo, lfo, fmac(blk.toneEnv, env, blk.tone)), K(0x3dcccccd), 1.0f);
    return T.lofiBal[clampi(ftrc(mul(t, 127.0f)), 0, 127)];
}

void XtCosmWs::noteOn(const XtWsBlock& b, float env1Start, float env1Out, float r1, float lfo1,
                      float env2Start, float env2Out, float r2, float lfo2) {
    for (float& x : s) x = 0.0f;                       // 0x894edf70 clears D+0x1c…0x88
    blk = b;
    drv = driveOf(env1Start, lfo1);                    // 0x894ec4c0
    ton = toneOf(env2Start, lfo2);
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    setBlock(b, env1Out, lfo1, env2Out, lfo2);
    lvl = lvlT;                                        // 0x894ee160
}

void XtCosmWs::setBlock(const XtWsBlock& b, float env1, float lfo1, float env2, float lfo2) {
    blk = b;
    lvlT = mul(b.level, 0.125f);
    drvT = driveOf(env1, lfo1);
    tonT = toneOf(env2, lfo2);
}

void XtCosmWs::update(float env1, float r1, float lfo1, float env2, float r2, float lfo2) {
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    drvT = driveOf(env1, lfo1);
    tonT = toneOf(env2, lfo2);
}

void XtCosmWs::process(float* lr, float scale, bool stereo) {
    const float d1 = mul(sub(drvT, drv), rate1), d2 = mul(sub(tonT, ton), rate2);
    lvl = fmac(K(0x3dcccccd), sub(lvlT, lvl), lvl);
    const bool post = blk.type >= 3;                   // 0x89503ef0: types 3…5 shape first
    const float* const C = T.wsCurve[clampi(post ? blk.type - 3 : blk.type, 0, 2)];
    const float in = K(0x319fffff), unscale = 1.0f / scale;    // 10/2^31, a unit below
    auto shape = [&](float x) {                        // x on the XT's scale, out too
        const float y = fmac(mul(x, in), 64.0f, 64.0f);
        const int i = ftrc(y);
        const float f = sub(y, flt(i));
        float c;
        if (i >= 127) c = C[127];
        else if (i < 0) c = C[0];
        else c = fmac(sub(1.0f, f), C[i], mul(C[i + 1], f));
        return mul(add(mul(sub(mul(K(0x3c800000), y), 1.0f), sub(1.0f, drv)), mul(c, drv)), K(0x4f000000));
    };
    const float kDc = K(0x3a83126e);                   // 0.001, a unit below
    const float drv0 = drv, ton0 = ton;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const st = s + 14 * ch;
        drv = drv0; ton = ton0;
        float a = st[post ? 3 : 0], b = st[post ? 4 : 1], c = st[post ? 5 : 2], k = 0;
        for (int i = 0; i < 32; ++i) {
            if ((i & 3) == 0) {                            // before every fourth sample
                drv = add(drv, d1);
                ton = add(ton, d2);
                if (!post) { const float u = sub(1.0f, drv); k = add(mul(mul(u, u), K(0x3f733333)), K(0x3d4ccccd)); }   // 0.95, 0.05
            }
            const float x = mul(X.in(i), scale);
            float v;
            if (!post) {
                b = fmac(a, ton, b);
                a = fmac(sub(sub(x, b), a), k, a);
                v = sub(shape(b), c);
            } else {
                const float w = shape(x);
                b = fmac(ton, a, b);
                a = fmac(ton, sub(sub(w, a), b), a);
                v = sub(b, c);
            }
            c = fmac(kDc, v, c);
            X.out(i, mul(mul(v, lvl), unscale));
        }
        st[post ? 3 : 0] = a; st[post ? 4 : 1] = b; st[post ? 5 : 2] = c;
    }
}


// ── OD/Dist ──

XtOdBlock xtOdBlock(const XtOdParams& p, int key, float velA, float velB) {
    XtOdBlock b;
    b.ds = (int16_t)p.type != 0;
    b.level = div(flt(T.gain[clampi((int16_t)p.level, 0, 127)]), 32768.0f);       // not clamped in rom.2: 0…127 as stored
    b.drive = div(flt(T.gain[clampi((int16_t)p.drive, 0, 127)]), 32768.0f);
    b.driveLfo = sq63(clampi((int16_t)p.driveLfo, -63, 63));
    b.driveEnv = envDepth(velA, p.driveEnv);
    b.tone = keyTone(p.tone, p.toneKf, key);
    b.toneLfo = sq63(clampi((int16_t)p.toneLfo, -63, 63));
    b.toneEnv = envDepth(velB, p.toneEnv);
    return b;
}

float XtCosmOd::driveOf(float env, float lfo) const {
    return fmac(clampf(fmac(blk.driveLfo, lfo, fmac(blk.driveEnv, env, blk.drive)), 0.0f, 1.0f), 12.0f, 1.0f);
}

float XtCosmOd::toneOf(float env, float lfo, float lo) const {
    const float t = clampf(fmac(blk.toneLfo, lfo, fmac(blk.toneEnv, env, blk.tone)), lo, 1.0f);
    return T.lofiBal[clampi(ftrc(mul(t, 127.0f)), 0, 127)];
}

void XtCosmOd::noteOn(const XtOdBlock& b, float env1Start, float env1Out, float r1, float lfo1,
                      float env2Start, float env2Out, float r2, float lfo2) {
    for (float& x : s) x = 0.0f;                       // 0x894edf70 clears D+0x1c…0x88
    blk = b;
    drv = driveOf(env1Start, lfo1);                    // 0x894ec3a8
    ton = toneOf(env2Start, lfo2, K(0x3dcccccd));
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    setBlock(b, env1Out, lfo1, env2Out, lfo2);
    lvl = b.level;                                     // 0x894ee142
}

void XtCosmOd::setBlock(const XtOdBlock& b, float env1, float lfo1, float env2, float lfo2) {
    if (b.ds != blk.ds) return;                        // 0x894ee4a0: another code's block is not copied
    blk = b;
    drvT = driveOf(env1, lfo1);                        // 0x894ecce0 (0x894ecdd0 for DS)
    tonT = toneOf(env2, lfo2, 0.0f);                   // within 0…1 here, 0.1…1 elsewhere
}

void XtCosmOd::update(float env1, float r1, float lfo1, float env2, float r2, float lfo2) {
    rate1 = mul(r1, 4.0f);
    rate2 = mul(r2, 4.0f);
    drvT = driveOf(env1, lfo1);
    tonT = toneOf(env2, lfo2, K(0x3dcccccd));
}

void XtCosmOd::process(float* lr, float scale, bool stereo) {
    const float d1 = mul(sub(drvT, drv), rate1), d2 = mul(sub(tonT, ton), rate2);
    lvl = fmac(K(0x3dcccccd), sub(blk.level, lvl), lvl);
    const float unscale = 1.0f / scale;
    const float kHp1 = K(0x3d0346db), kLp = K(0x3ea7c6fb), kHpOd = K(0x3d463f14);   // 0.03205, 0.32769, 0.0484
    auto clip = [](float v, float m) { return v > m ? m : (-m > v ? -m : v); };
    // the clip stage: this sample's and the midpoint's, then 0.25, 0.5, 0.25 with the last sample's
    auto stage = [&](float cur, float mid, float m, float& last) {
        const float c = clip(cur, m);
        const float y = add(fmac(c, 0.25f, mul(clip(mid, m), 0.5f)), mul(last, 0.25f));
        last = c;
        return y;
    };
    const float drv0 = drv, ton0 = ton;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const s = this->s + 14 * ch;
        drv = drv0; ton = ton0;
        for (int i = 0; i < 32; ++i) {
            if ((i & 3) == 0) {                            // before every fourth sample
                drv = add(drv, d1);
                ton = add(ton, d2);
            }
            const float x = mul(X.in(i), scale);
            float out;
            if (blk.ds) {                                  // 0x894fc570
                const float hp = sub(x, s[0]);
                s[0] = fmac(hp, kHp1, s[0]);
                const float p = s[1];
                s[1] = fmac(sub(hp, s[1]), kLp, s[1]);
                const float y = stage(mul(s[1], drv), mul(mul(add(p, s[1]), 0.5f), drv), 0x1p28f, s[2]);
                s[4] = fmac(ton, s[3], s[4]);
                s[3] = fmac(ton, sub(sub(y, s[3]), s[4]), s[3]);
                out = mul(s[4], lvl);
            } else {                                       // 0x894fef70
                const float hp = sub(x, s[0]);
                s[0] = fmac(hp, kHpOd, s[0]);
                const float mid = mul(mul(add(hp, s[1]), 0.5f), drv);
                s[1] = hp;
                const float y = stage(mul(hp, drv), mid, 0x1p29f, s[2]);
                s[3] = fmac(kLp, sub(y, s[3]), s[3]);
                const float h2 = sub(s[3], s[4]);
                s[4] = fmac(h2, kHp1, s[4]);
                const float mid2 = mul(add(h2, s[5]), 0.5f);
                s[5] = h2;
                const float y2 = stage(h2, mid2, 0x1p28f, s[6]);
                s[8] = fmac(ton, s[7], s[8]);
                s[7] = fmac(ton, sub(sub(y2, s[8]), s[7]), s[7]);
                out = mul(lvl, s[8]);
            }
            X.out(i, mul(out, unscale));
        }
    }
}


// ── The Amp Simulator ──

XtAmpBlock xtAmpBlock(const XtAmpParams& p, float velA) {
    XtAmpBlock b;
    b.type = (int8_t)p.type;
    b.bass = add(div(mul(flt(clampi((int16_t)p.bass, 0, 127)), 4.0f), 127.0f), 0.0f);
    b.middle = add(div(flt(clampi((int16_t)p.middle, 0, 127)), 127.0f), 0.0f);
    b.treble = add(div(mul(flt(clampi((int16_t)p.treble, 0, 127)), 2.0f), 127.0f), 0.0f);
    b.level = div(flt(T.gain[clampi((int16_t)p.level, 0, 127)]), 32768.0f);       // not clamped in rom.2: 0…127 as stored
    b.gain = div(flt(T.gain[clampi((int16_t)p.gain, 0, 127)]), 32768.0f);
    b.gainEnv = envDepth(velA, p.gainEnv);
    b.gainLfo = sq63(clampi((int16_t)p.gainLfo, -63, 63));
    return b;
}

float XtCosmAmp::gainOf(float env, float lfo) const {
    return fmac(clampf(fmac(blk.gainLfo, lfo, fmac(blk.gainEnv, env, blk.gain)), 0.0f, 1.0f), 7.0f, 1.0f);
}

void XtCosmAmp::noteOn(const XtAmpBlock& b, float env1Start, float env1Out, float r1, float lfo1) {
    for (float& x : st) x = 0.0f;                      // 0x894edf70 clears D+0x1c…0x88
    blk = b;
    g = gainOf(env1Start, lfo1);                       // 0x894ec540
    rate1 = mul(r1, 4.0f);
    setBlock(b, env1Out, lfo1);
    sl[0] = b.level; sl[1] = b.treble; sl[2] = b.middle; sl[3] = b.bass;   // 0x894ee170
}

void XtCosmAmp::setBlock(const XtAmpBlock& b, float env1, float lfo1) {
    blk = b;
    gT = gainOf(env1, lfo1);
}

void XtCosmAmp::update(float env1, float r1, float lfo1) {
    rate1 = mul(r1, 4.0f);
    gT = gainOf(env1, lfo1);
}

void XtCosmAmp::process(float* lr, float scale, bool stereo) {
    const float d1 = mul(sub(gT, g), rate1);
    const float k01 = K(0x3dcccccd);
    sl[0] = fmac(k01, sub(blk.level, sl[0]), sl[0]);
    sl[1] = fmac(k01, sub(blk.treble, sl[1]), sl[1]);
    sl[2] = fmac(k01, sub(blk.middle, sl[2]), sl[2]);
    sl[3] = fmac(k01, sub(blk.bass, sl[3]), sl[3]);
    const float level = sl[0], treble = sl[1], mid = sl[2], bass = sl[3];
    const float kIn = K(0x2fffffff), kOut = K(0x4f000000), unscale = 1.0f / scale;   // 2^−31 a unit low, 2^31
    auto clip = [](float v) { return v > 0.5f ? 0.5f : (-0.5f > v ? -0.5f : v); };
    // the clip stage: this sample (v) and the midpoint (m), both already doubled
    auto stage = [&](float v, float m, float& last) {
        const float c = clip(v), mc = clip(m), prev = last;
        last = c;
        return fmac(0.5f, mc, fmac(prev, 0.25f, mul(c, 0.25f)));
    };
    auto cubic = [](float y) {                         // (y³ − 0.5·y² − 4·y)/7
        const float y2 = mul(y, y), y3 = mul(y, y2);
        return fmac(y3, K(0x3e12491a), fmac(y2, K(0xbd92495d), mul(y, K(0xbf12492b))));
    };
    // The stereo routine (0x894fa890) clears the Type it has just read: always the first amp
    const int type = stereo ? 0 : blk.type;
    const float g0 = g;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const s = st + 14 * ch;
        g = g0;
        for (int i = 0; i < 32; ++i) {
            if ((i & 3) == 0) g = add(g, d1);              // before every fourth sample
            float u = mul(mul(mul(X.in(i), scale), kIn), g);
            float out;
            if (type == 1) {                               // 0x894f7f00
                u = sub(u, s[0]); s[0] = fmac(K(0x3b3e3630), u, s[0]);
                const float p = s[1];
                u = sub(u, s[1]); s[1] = fmac(K(0x3f149a55), u, s[1]);
                const float z = cubic(stage(mul(2.0f, s[1]), add(p, s[1]), s[2]));
                const float hi = sub(z, s[3]); s[3] = fmac(K(0x3e7531da), hi, s[3]);
                const float h = sub(s[3], s[4]); s[4] = fmac(K(0x3d80db26), h, s[4]);
                const float t = fmac(bass, s[4], fmac(mid, h, mul(hi, treble)));
                const float m2 = mul(add(t, s[5]), 8.0f);
                s[5] = t;
                const float z2 = cubic(stage(mul(t, 16.0f), m2, s[6]));
                const float hp = sub(z2, s[7]); s[7] = fmac(K(0x3bbe3631), hp, s[7]);
                out = mul(mul(hp, level), kOut);
            } else if (type == 2) {                        // 0x894f8450
                u = sub(u, s[0]); s[0] = fmac(K(0x3b39ecf5), u, s[0]);
                u = sub(u, s[1]); s[1] = fmac(K(0x3e6d0586), u, s[1]);
                const float h = sub(s[1], s[2]); s[2] = fmac(K(0x3cca1994), h, s[2]);
                const float t = fmac(bass, s[2], fmac(mid, h, mul(u, treble)));
                const float m = add(s[3], t);
                s[3] = t;
                const float z = cubic(stage(mul(t, 2.0f), m, s[4]));
                const float hp = sub(z, s[5]); s[5] = fmac(K(0x3c88b6f3), hp, s[5]);
                const float m2 = mul(add(s[6], hp), 8.0f);
                s[6] = hp;
                const float z2 = cubic(stage(16.0f, m2, s[7]));    // 16 in place of 16·hp, as the firmware has it
                s[8] = fmac(K(0x3e8b50b1), sub(z2, s[8]), s[8]);
                const float d = sub(s[8], s[9]); s[9] = fmac(K(0x3c3252ce), d, s[9]);
                out = mul(mul(d, level), kOut);
            } else {                                       // 0x894f79d0 (Type 0; D+0x28 unused)
                u = sub(u, s[0]); s[0] = fmac(K(0x3bedc3bc), u, s[0]);
                const float p = s[1];
                u = sub(u, s[1]); s[1] = fmac(K(0x3f1de3fc), u, s[1]);
                const float z = cubic(stage(mul(2.0f, s[1]), add(p, s[1]), s[2]));
                const float p4 = s[4];
                s[4] = fmac(K(0x3e05be1a), sub(z, s[4]), s[4]);
                const float z2 = cubic(stage(mul(s[4], 16.0f), mul(add(p4, s[4]), 8.0f), s[5]));
                const float hi = sub(z2, s[6]); s[6] = fmac(K(0x3e6c4751), hi, s[6]);
                const float h = sub(s[6], s[7]); s[7] = fmac(K(0x3d1d84e1), h, s[7]);
                const float t = fmac(bass, s[7], fmac(mid, h, mul(hi, treble)));
                out = mul(mul(t, kOut), level);
            }
            X.out(i, mul(out, unscale));
        }
    }
}


// ── The Speaker Simulator ──

void XtCosmSpk::noteOn(const XtSpkBlock& b) {
    for (float& x : s) x = 0.0f;
    type = b.type;
}

void XtCosmSpk::process(float* lr, bool stereo) {
    const float* const C = T.spk[clampi(type, 0, 11)];
    // s[k] is the routine's fr(k + 2): band, lo, y', y'', w', w'', o1', o1'',
    // o2', o2'', o3', o3'', o4', and one it never writes
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const s = this->s + 14 * ch;
        for (int i = 0; i < 32; ++i) {
            s[1] = fmac(C[8], s[0], s[1]);
            const float hp = sub(fmac(C[9], s[0], X.in(i)), s[1]);
            s[0] = fmac(C[8], hp, s[0]);
            const float y = fmac(C[2], s[3], fmac(C[1], s[2], mul(hp, C[0])));
            s[3] = s[2]; s[2] = y;
            const float w = fmac(C[11], s[5], fmac(C[10], s[4], mul(y, C[3])));
            const float o1 = fmac(C[16], s[7], fmac(C[15], s[6], fmac(C[14], s[5], fmac(C[13], s[4], mul(w, C[12])))));
            s[5] = s[4]; s[4] = w;
            const float o2 = fmac(C[21], s[9], fmac(C[20], s[8], fmac(C[19], s[7], fmac(C[18], s[6], mul(o1, C[17])))));
            s[7] = s[6]; s[6] = o1;
            const float o3 = fmac(C[26], s[11], fmac(C[25], s[10], fmac(C[24], s[9], fmac(C[23], s[8], mul(o2, C[22])))));
            s[9] = s[8]; s[8] = o2;
            const float o4 = fmac(C[7], s[13], fmac(C[6], s[12], fmac(C[5], s[11], mul(o3, C[4]))));   // o3'', not o3'
            s[11] = s[10]; s[10] = o3; s[12] = o4;
            X.out(i, fmac(0.5f, o4, o3));
        }
    }
}


// ── The Compressor ──

XtCompBlock xtCompBlock(const XtCompParams& p) {
    XtCompBlock b;
    b.attack = add(div(flt(clampi((int16_t)p.attack, 0, 127)), 127.0f), 0.0f);
    b.sustain = add(div(flt(clampi((int16_t)p.sustain, 0, 127)), 127.0f), 0.0f);
    const int l = (int16_t)p.level;
    if (l > 100) b.gain = fmac(div(flt(l - 100), 27.0f), 3.0f, 1.0f);
    else { const float g = div(flt(l), 100.0f); b.gain = mul(g, g); }
    return b;
}

XtCosmComp::XtCosmComp() : buf(kLen, 0.0f), bufR(kLen, 0.0f) {}

void XtCosmComp::noteOn(const XtCompBlock& b) {
    w = kLen;                                          // 0xcc2: the first sample goes to 0
    std::fill(buf.begin(), buf.end(), 0.0f);
    std::fill(bufR.begin(), bufR.end(), 0.0f);
    setBlock(b);
    sl[0] = fac; sl[1] = sus; sl[2] = gn;              // 0x894ee390
    gt[0] = gs[0] = gt[1] = gs[1] = add(div(mul(sus, K(0x4d000000)), add(fac, K(0x49800000))), sub(1.0f, sus));
    env[0] = env[1] = fac;
}

void XtCosmComp::setBlock(const XtCompBlock& b) {
    fac = fmac(sub(1.0f, b.attack), K(0x3d8f5c29), K(0x3f83d709));               // 1.03 + 0.07·(1 − Attack)
    sus = b.sustain;
    gn = b.gain;
}

void XtCosmComp::process(float* lr, float scale, bool stereo) {
    const float k01 = K(0x3dcccccd);
    sl[0] = fmac(k01, sub(fac, sl[0]), sl[0]);
    sl[1] = fmac(k01, sub(sus, sl[1]), sl[1]);
    sl[2] = fmac(k01, sub(gn, sl[2]), sl[2]);
    const float f = sl[0], s = sl[1], g = sl[2], unscale = 1.0f / scale;
    const int w0 = w;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const B = (ch ? bufR : buf).data();         // D+8, R's D+0x10
        float& gtc = gt[ch];
        float& gsc = gs[ch];
        float& e = env[ch];
        w = w0;
        for (int i = 0; i < 32; ++i) {
            if (++w >= kLen) w = 0;
            int r = w - 60;
            if (r < 0) r += kLen;
            const float x = mul(X.in(i), scale);
            B[w] = x;
            gsc = fmac(sub(gtc, gsc), K(0x3d4ccccd), gsc);                             // 0.05
            X.out(i, mul(mul(B[r], gsc), unscale));
            if ((x < 0.0f ? -x : x) > e) e = add(mul(e, f), K(0x48010e80));           // + 132154
            else e = mul(e, K(0x3f7fdf3a));                                             // × 0.9995
            gtc = mul(add(sub(mul(div(K(0x4d000000), add(e, K(0x49800000))), s), s), 1.0f), g);   // 2^27/(e + 2^20)
        }
    }
}


// ── The Limiter ──

XtLimBlock xtLimBlock(const XtLimParams& p) {
    XtLimBlock b;
    b.ratio = (int8_t)p.ratio;
    b.threshold = div(flt(T.gain[clampi((int16_t)p.threshold, 0, 127)]), 32768.0f);   // not clamped in rom.2: 0…127 as stored
    b.attack = div(flt(T.gain[clampi((int16_t)p.attack, 0, 127)]), 32768.0f);
    b.release = div(flt(T.gain[clampi((int16_t)p.release, 0, 127)]), 32768.0f);
    const int l = (int16_t)p.level;
    if (l > 100) b.gain = fmac(div(flt(l - 100), 27.0f), 3.0f, 1.0f);
    else { const float g = div(flt(l), 100.0f); b.gain = mul(g, g); }
    return b;
}

XtCosmLim::XtCosmLim() : buf(kLen, 0.0f), bufR(kLen, 0.0f) {}

void XtCosmLim::noteOn(const XtLimBlock& b) {
    w = kLen;                                          // 0xcc2: the first sample goes to 0
    std::fill(buf.begin(), buf.end(), 0.0f);
    std::fill(bufR.begin(), bufR.end(), 0.0f);
    setBlock(b);
    g[0] = s[0] = g[1] = s[1] = 1.0f;                  // 0x894ee410
}

void XtCosmLim::setBlock(const XtLimBlock& b) {
    slp = T.limSlope[b.ratio & 3];                     // the byte as an index (0…3)
    thr = fmac(b.threshold, K(0x4d800000), K(0x49800000));                     // ·2^28 + 2^20
    att = fmac(sub(1.0f, b.attack), K(0x2e5be6ff), K(0x2cafebfe));            // ·5e-11 + 5e-12
    rel = fmac(sub(1.0f, b.release), K(0x2e5be6ff), K(0x29e12e13));           // ·5e-11 + 1e-13
    gn = b.gain;
    sl[0] = thr; sl[1] = att; sl[2] = rel; sl[3] = gn;
}

void XtCosmLim::process(float* lr, float scale, bool stereo) {
    const float k01 = K(0x3dcccccd);
    sl[1] = fmac(k01, sub(att, sl[1]), sl[1]);
    sl[2] = fmac(k01, sub(rel, sl[2]), sl[2]);
    sl[0] = fmac(k01, sub(thr, sl[0]), sl[0]);
    sl[3] = fmac(k01, sub(gn, sl[3]), sl[3]);
    const float t = sl[0], ra = sl[1], rr = sl[2], gain = sl[3], unscale = 1.0f / scale;
    const int w0 = w;
    for (int ch = 0; ch < passes(stereo); ++ch) {
        const Chan X{ lr, ch, stereo };
        float* const B = (ch ? bufR : buf).data();         // D+8, R's D+0x10
        float& gc = g[ch];
        float& sc = s[ch];
        w = w0;
        for (int i = 0; i < 32; ++i) {
            if (++w >= kLen) w = 0;
            int r = w - 10;
            if (r < 0) r += kLen;
            const float x = mul(X.in(i), scale);
            B[w] = x;
            const float a = x < 0.0f ? -x : x;
            float want = a;
            if (a > t) want = fmac(sub(1.0f, slp), t, mul(a, slp));
            const float now = mul(a, gc);
            gc = fmac(sub(want, now), want > now ? rr : ra, gc);
            sc = fmac(sub(gc, sc), K(0x3c23d709), sc);                                  // 0.01
            X.out(i, mul(mul(mul(B[r], sc), gain), unscale));
        }
    }
}

// The check of all this against the firmware, xt_cosm, is XtCosmCheck.h and its files (XT_COSM_MAIN; from v675).
