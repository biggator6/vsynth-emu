// The XT's analog oscillator — see XtAnalog.h.  Single precision as the SH-4 computes it (XtFloat.h).
#include "XtAnalog.h"
#include "XtAnalogSys.h"
#include "XtCosm.h"
#include "XtFloat.h"
#include "XtOsc.h"
#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>

namespace {

constexpr uint32_t kRomBase = 0x89300000;
// the parameter descriptors (12 bytes per ID: storage, then int16 centre,
// default, minimum, maximum) and the level curve (128 shorts)
constexpr uint32_t kDescTab = 0x897a167c, kLevelTab = 0x897cfcb8;
// HQ-SAW's and HQ-SQUARE's band-limited impulse (A, by its centre, ±4608)
// and its window (B, ±8192), end to end in rom.2; the routines reach them
// through the pointers at 0x8987c898/0x8987c89c, set at startup
constexpr uint32_t kHqA = 0x897d94dc, kHqB = 0x897e5ce0;
constexpr int kHqAHalf = XtAnalogHq::kAHalf, kHqBHalf = XtAnalogHq::kBHalf, kHqN = XtAnalogHq::kFloats;
// the LA waveforms' Tone Keyfollow, by its value 0…14
constexpr uint32_t kLaToneKf = 0x897d4c6c;
// SUPER-SAW's Detune curve (128 shorts)
constexpr uint32_t kSsDetuneTab = 0x897cef58;

struct Tables {
    uint16_t level[128];
    int sys[kSysN];                 // default − centre, as the parameter getter returns them
    float hq[kHqN];                 // A then B
    float toneKf[15];
    uint16_t ssDetune[128];
    const float* hqA = hq + kHqAHalf;
    const float* hqB = hq + 2 * kHqAHalf + 1 + kHqBHalf;
    bool ok = false;
} T;

using namespace xtf;
inline float fmac(float a, float b, float c) { return add(mul(a, b), c); }   // FMAC: the product, then the sum
inline int clampi(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
inline float clamp01(float x) { return x > 1.0f ? 1.0f : (0.0f > x ? 0.0f : x); }
constexpr float K(uint32_t u) { return std::bit_cast<float>(u); }               // a constant as rom.2 stores it
inline int sys(int id) { return T.sys[id - kSys0]; }

// (d/63)·|d/63|
inline float sq63(int d) {
    const float x = div(flt((int16_t)d), 63.0f);
    return mul(d < 0 ? -x : x, x);
}

// Fat (0x894e1010): F/127 within 0…1, + (key − 60)·KF/1200 within 0…1
// The curves' index (0x894e5060 and the like): knob + 64 if above 1, + the Matrix's sum ·127/12000 toward 0, +
// the D-Beam's, within 0…127
int curveIndex(int knob, int ctrl, int beam) {
    const int i = (int16_t)(knob + 64);
    const int32_t c = 127 * (int32_t)(int16_t)ctrl;
    int32_t q = (int32_t)(((int64_t)c * 0x057619f1) >> 32) >> 8;
    q += (int32_t)((uint32_t)q >> 31);
    return clampi((i > 1 ? i : 0) + (int16_t)q + beam, 0, 127);
}

float fatCurve(int f, int kf10, int dk, int ctrl) {
    const float x = clamp01(add(div(flt((int16_t)f), 127.0f), div(flt((int16_t)ctrl), 12000.0f)));
    return clamp01(add(div(flt((int16_t)kf10 * (int16_t)dk), 1200.0f), x));
}

// Pulse Width (0x894e0ea0): PW within ±63, + (key − 60)·KF·126/1200, + 63;
// the integer part (toward zero) wrapped into 0…126, the fraction kept; /126
float pwCurve(int pw, int kf10, int dk, int ctrl, int b0, int b1) {
    float x = add(div(mul(flt((int16_t)ctrl), 63.0f), 12000.0f), flt((int16_t)pw));
    x = x > 63.0f ? 63.0f : (-63.0f > x ? -63.0f : x);
    // the D-Beam's: (b1 − b0/2)·63/127
    const float beam = div(mul(sub(flt(b1), div(flt(b0), 2.0f)), 63.0f), 127.0f);
    const float y = add(add(beam, add(div(mul(flt((int16_t)dk * (int16_t)kf10), 126.0f), 1200.0f), x)), 63.0f);
    int i = ftrc(y);
    const float frac = sub(y, flt(i));
    if (i < 0) i = i % 126 + 126;
    else if (i > 126) i = i % 126;
    return div(add(flt(i), frac), 126.0f);
}

// SUPER-SAW's knobs index 0…127 from their value + 64 (below 2: 0), then:
// Pulse Width the saws' spread (0x894e5060): (curve/2 + 2)/32767 + (key − 60)·KF·
// 0.019532/12000, within 6.1e−5…0.019593
float ssDetuneCurve(int pw, int kf10, int dk, int ctrl, int beam) {
    int i = curveIndex(pw, ctrl, beam);
    const float x = add(div(flt((T.ssDetune[i] >> 1) + 2), K(0x46fffe00)),
                        div(mul(flt((int16_t)kf10 * (int16_t)dk), K(0x3ca00193)), 12000.0f));
    return x > K(0x3ca0817f) ? K(0x3ca0817f) : (K(0x387fda3f) > x ? K(0x387fda3f) : x);
}

// Detune the side saws' level (0x894e5140), with Fat's KF: (64·i + 400)/32767
// + (key − 60)·KF·0.248055/12000, within 0.012207…0.260262
float ssMixCurve(int detune, int kf10, int dk, int ctrl) {
    int i = curveIndex(detune, ctrl, 0);
    const float x = add(div(flt((i << 6) + 400), K(0x46fffe00)),
                        div(mul(flt((int16_t)kf10 * (int16_t)dk), K(0x3e7e0221)), 12000.0f));
    return x > K(0x3e854110) ? K(0x3e854110) : (K(0x3c47ffde) > x ? K(0x3c47ffde) : x);
}

// FEEDBACK-OSC's, by the same index: Pulse Width the second tap's place
// (0x894e5210), i/254 + (key − 60)·KF·½/12000, within 0…½
float fbTapCurve(int pw, int kf10, int dk, int ctrl, int beam) {
    int i = curveIndex(pw, ctrl, beam);
    const float x = add(div(mul(flt((int16_t)kf10 * (int16_t)dk), 0.5f), 12000.0f), div(flt(i), 254.0f));
    return x > 0.5f ? 0.5f : (0.0f > x ? 0.0f : x);
}

// Detune the second tap's level (0x894e5320), with Fat's KF: 1 − ((127 − i)/
// 127)² + (key − 60)·KF/12000, within 0…1
float fbLevelCurve(int detune, int kf10, int dk, int ctrl) {
    int i = curveIndex(detune, ctrl, 0);
    const float n = div(flt(127 - i), 127.0f);
    return clamp01(add(div(flt((int16_t)kf10 * (int16_t)dk), 12000.0f), sub(1.0f, mul(n, n))));
}

// X-MOD's depth from the Pulse Width (0x894e53d0), by the same index: i/127 +
// (key − 60)·KF/12000, within 0…1
float xmDepthCurve(int pw, int kf10, int dk, int ctrl, int beam) {
    int i = curveIndex(pw, ctrl, beam);
    return clamp01(add(div(flt((int16_t)kf10 * (int16_t)dk), 12000.0f), div(flt(i), 127.0f)));
}

// With the sub oscillator on, the second wave's depths and Detune in cents
// (0x894e1090, 0x894e2974): |d| to 10: d; to 15: 2d − 10; to 31: 5d − 55; to 51:
// 25d − 675; above: 50d − 1950; with d's sign
float subCents(float d) {
    const bool neg = 0.0f > d;
    const float x = neg ? -d : d, s = neg ? -1.0f : 1.0f;
    if (!(x > 10.0f)) return mul(add(x, 0.0f), s);
    if (!(x > 15.0f)) return mul(fmac(x, 2.0f, -10.0f), s);
    if (!(x > 31.0f)) return mul(fmac(x, 5.0f, -55.0f), s);
    if (!(x > 51.0f)) return mul(fmac(x, 25.0f, -675.0f), s);
    return mul(fmac(x, 50.0f, -1950.0f), s);
}

// Detune as octaves (0x894e1090): d/63 at ±12000, within that, through the curve
// /1200, + (key − 60)·KF/120/1200, within ±1
float subDetuneCurve(int detune, int kf10, int dk, int ctrl) {
    const float kf = div(mul(flt((int16_t)kf10 * (int16_t)dk), K(0x3c088889)), 1200.0f);
    float x = add(div(mul(flt((int16_t)detune), 12000.0f), 63.0f), flt((int16_t)ctrl));
    x = x > 12000.0f ? 12000.0f : (-12000.0f > x ? -12000.0f : x);
    const float c = add(div(subCents(mul(div(x, 12000.0f), 63.0f)), 1200.0f), kf);
    return c > 1.0f ? 1.0f : (-1.0f > c ? -1.0f : c);
}

// The waveform's level at the note's pitch (0x894e1350), for the patch's
// waveform; SUPER-SAW, FEEDBACK-OSC and X-MOD take the Saw's
float waveLevel(int wave, int pitch10) {
    const int w = wave >= 0 && wave <= 10 ? wave : 0;
    const int bias = (int8_t)sys(kBias + w), upper = (int8_t)sys(kUpperKf + w), lower = (int8_t)sys(kLowerKf + w);
    const int level = (int8_t)sys(kLevel + w);
    const int d = pitch10 - bias * 1000;
    const int m = d >= 0 ? d * upper : -d * lower;
    float f = add(div(flt(m), 6.0e6f), 1.0f);
    if (0.0f > f) f = 0.0f;
    return mul(div(flt(T.level[level & 0x7f]), 32768.0f), f);
}

constexpr float kHalf = 0.5f;
// the Pulse Width within m…1 − m (0x89507480)
inline float withinM(float x, float m) {
    const float top = sub(1.0f, m);
    return kHalf > x ? (m > x ? m : x) : (x > top ? top : x);
}
constexpr float kPwLo = K(0x3b820880), kPwSpan = K(0x3f7df7de);   // 0.0039683, 0.992063
constexpr float kFatMin = K(0x3b7f9723), kFatFloor = K(0x3b03126f); // 0.0039, 0.002
constexpr float kImpactLog = K(0xc1265ad5);    // the firmware's logf(3.05185e-5) (0x89531b78 on 0x38000100)
constexpr float kImpactPeriod = K(0x42c8745c); // 100.227 = 44100/440
constexpr float kPhaseInc = K(0x3ba377ee);     // 220/44100 per sample at ratio 1: two cycles a phase
constexpr float kFull = K(0x4effffff);         // 2^31 − 128
constexpr float kFull31 = K(0x4f000000);       // 2^31

} // namespace

bool xtAnalogLoadTables(const char* romPath) {
    T.ok = false;
    FILE* f = romPath ? std::fopen(romPath, "rb") : nullptr;
    if (!f) return false;
    bool ok = std::fseek(f, (long)(kLevelTab - kRomBase), SEEK_SET) == 0 && std::fread(T.level, 2, 128, f) == 128;
    for (int i = 0; ok && i < kSysN; ++i) {
        int16_t d[2];
        ok = std::fseek(f, (long)(kDescTab + 12u * (uint32_t)(kSys0 + i) + 4 - kRomBase), SEEK_SET) == 0 && std::fread(d, 2, 2, f) == 2;
        T.sys[i] = d[1] - d[0];
    }
    ok = ok && std::fseek(f, (long)(kHqA - 4u * kHqAHalf - kRomBase), SEEK_SET) == 0 && std::fread(T.hq, 4, kHqN, f) == (size_t)kHqN;
    ok = ok && std::fseek(f, (long)(kLaToneKf - kRomBase), SEEK_SET) == 0 && std::fread(T.toneKf, 4, 15, f) == 15;
    ok = ok && std::fseek(f, (long)(kSsDetuneTab - kRomBase), SEEK_SET) == 0 && std::fread(T.ssDetune, 2, 128, f) == 128;
    std::fclose(f);
    static_assert(kHqA + 4u * (kHqAHalf + 1) == kHqB - 4u * kHqBHalf, "A ends where B starts");
    T.ok = ok && T.level[127] == 32768 && sys(kSawSlope) == 100 && T.hqA[0] == 2.0f && T.hqB[0] == 1.0f && T.hqA[kHqAHalf] == 0.0f
           && T.toneKf[3] == 0.0f && T.toneKf[14] == 2.0f;
    return T.ok;
}

bool xtAnalogTablesLoaded() { return T.ok; }

int xtAnalogCode(int wave) {
    static const int code[14] = { 2, 3, 4, 6, 5, 7, 0, 1, 8, 10, 9, 11, 12, 13 };
    return wave >= 1 && wave <= 13 ? code[wave] : 2;      // the converter's default case: SAW
}

bool xtAnalogPlays(int wave) { return xtAnalogCode(wave) <= 13; }

void xtAnalogMix(float* lr, const float* b, float scale) {
    for (int i = 0; i < 64; ++i) lr[i] = add(lr[i], b[i] * scale);
}

const XtToneStep* xtToneOrder(int structure) {
    using S = XtToneStep;
    static const XtToneStep order[3][6] = {
        { S::Osc2, S::Osc1, S::Mod, S::Cosm1, S::Cosm2, S::End },
        { S::Osc2, S::Osc1, S::Cosm1, S::Mod, S::Cosm2, S::End },
        { S::Osc2, S::Cosm2OnOsc2, S::Osc1, S::Cosm1, S::Mod, S::End },
    };
    return order[structure];
}

int xtCosmOsc(int structure, int k) { return structure == 2 && k == 1 ? 1 : 0; }

void xtModBlock(const XtModParams& p, XtModBlock& b) {
    const int type = p.on ? p.type : 0;
    if (type < 1 || type > 4) { b.type = 0; b.a = b.b = 1.0f; return; }
    b.type = (uint32_t)type;
    if (type == 4) { b.a = 1.0f; return; }
    b.c = 1.0f;
    if (type == 3) {
        b.a = div(flt(p.attack), 127.0f);
        b.b = div(flt(p.release), 127.0f);
    } else {
        b.a = 1.0f;
        b.b = div(flt(T.level[p.level]), 32768.0f);
    }
}

void XtMod::noteOn(const XtModBlock& b, bool stereo1, bool stereo2, bool osc1Analog, XtModShared& shared, int tone) {
    type_ = b.type;
    t[0] = b.a; t[1] = b.b; t[2] = b.c;
    stereo_ = stereo1 ? (stereo2 ? 1 : 2) : (stereo2 ? 3 : 0);
    analog_ = osc1Analog;
    shared_ = &shared;
    lineL = tone * XtModShared::kLine;
    lineR = (XtModShared::kTones + tone) * XtModShared::kLine;
    if (type_ == 1) t[0] = div(t[0], 2147483648.0f);
    if (type_ == 0) { g[0] = t[0]; g[1] = t[1]; }
    else if (type_ == 1 || type_ == 2) { g[0] = t[0]; g[1] = t[1]; g[2] = t[2]; }
    else if (type_ == 3) { g[0] = t[2]; env_ = 0.0f; }
    else if (type_ == 4) { sync_ = true; g[0] = g[1] = 0.0f; env_ = t[0]; }
    else sync_ = false;
    if (type_ == 2)
        for (int i = 0; i < XtModShared::kLine; ++i) shared.line[lineL + i] = shared.line[lineR + i] = 0.0f;
}

void XtMod::setBlock(const XtModBlock& b) {
    if (type_ == 4) sync_ = true;
    if (type_ == 0) { t[0] = b.a; t[1] = b.b; }
    else if (type_ == 1) { t[0] = div(b.a, 2147483648.0f); t[1] = b.b; t[2] = b.c; }
    else if (type_ == 2 || type_ == 3) { t[0] = b.a; t[1] = b.b; t[2] = b.c; }
    else if (type_ == 4) { env_ = b.a; return; }
    else return;
    sync_ = false;
}

bool XtMod::plain() const {
    return type_ == 0 && t[0] == 1.0f && t[1] == 1.0f && g[0] == 1.0f && g[1] == 1.0f;
}

uint32_t XtMod::routine() const {
    if (type_ == 2) return stereo_ ? 0x89527c50u : 0x89527b80u;
    if (type_ == 3) return stereo_ ? 0x89527aa0u : 0x895279d0u;
    if (type_ == 4) return analog_ ? 0x894f1aa0u : 0x894f1a40u;
    return type_ == 1 ? 0x89527e00u : 0x89527d80u;
}

void XtMod::process(float* out, const float* l1, const float* l2) {
    if (type_ == 4) { if (analog_) syncAnalog(out, l1, l2); else syncHold(out, l1); }
    else if (type_ == 3) envRing(out, l1, l2, stereo_ != 0);
    else if (type_ == 2 && stereo_) fmStereo(out, l1, l2);
    else if (type_ == 2) fm(out, l1, l2);
    else if (type_ == 1) ring(out, l1, l2);
    else mix(out, l1, l2);
}

namespace { const float kModStep = K(0x3c199999); }   // 0.009375, a unit below

void XtMod::mix(float* out, const float* l1, const float* l2) {
    const float da = mul(sub(t[0], g[0]), kModStep), db = mul(sub(t[1], g[1]), kModStep);
    float a = g[0], b = g[1];
    for (int i = 0; i < 32; ++i) {
        const float x = fmac(l2[2 * i], b, mul(l1[2 * i], a)), y = fmac(l2[2 * i + 1], b, mul(l1[2 * i + 1], a));
        out[2 * i] = x;
        out[2 * i + 1] = y;
        a = add(a, da);
        b = add(b, db);
    }
    g[0] = a;
    g[1] = b;
}

void XtMod::ring(float* out, const float* l1, const float* l2) {
    const float da = mul(sub(t[0], g[0]), kModStep), db = mul(sub(t[1], g[1]), kModStep), dc = mul(sub(t[2], g[2]), kModStep);
    float a = g[0], b = g[1], c = g[2];
    for (int i = 0; i < 64; i += 2) {
        const float x = mul(mul(add(mul(l2[i], a), b), c), l1[i]);
        const float y = mul(mul(add(mul(l2[i + 1], a), b), c), l1[i + 1]);
        out[i] = x;
        out[i + 1] = y;
        a = add(a, da);
        b = add(b, db);
        c = add(c, dc);
    }
    g[0] = a;
    g[1] = b;
    g[2] = c;
}

void XtMod::syncAnalog(float* out, const float* l1, const float* l2) {
    const float v = env_, r = sub(1.0f, v);
    for (int i = 0; i < 64; ++i) out[i] = fmac(l1[i], v, mul(l2[i], r));
}

void XtMod::syncHold(float* out, const float* l1) {
    const float v = env_, k = sub(1.0f, mul(v, 0.5f));
    float hl = g[0], hr = g[1];
    for (int i = 0; i < 32; ++i) {
        const float x = l1[2 * i], y = l1[2 * i + 1];
        if (mask_ & (1u << i)) { hl = mul(x, v); hr = mul(y, v); }
        out[2 * i] = mul(sub(x, hl), k);
        out[2 * i + 1] = mul(sub(y, hr), k);
    }
    g[0] = hl;
    g[1] = hr;
}

// ENV RING's level (0x895017e0), of L only in both routines.
static float modLevel(const float* l2) {
    float s = 0.0f;
    for (int i = 0; i < 32; ++i) {
        const float x = std::fabs(l2[2 * i]);
        s = add(s, x);
        if (i % 8 == 7) s = add(s, x);
    }
    return mul(s, K(0x2e7fffff));
}

void XtMod::envRing(float* out, const float* l1, const float* l2, bool stereo) {
    const float dg = mul(sub(t[2], g[0]), kModStep);
    float gain = g[0];
    const float level = modLevel(l2);
    const float tm = last_ > level ? t[1] : t[0];
    last_ = level;
    const float rate = fmac(sub(1.0f, tm), K(0x3ba3d70a), K(0x38d1b717));
    float e = env_;
    for (int i = 0; i < 32; ++i) {
        gain = add(gain, dg);
        const float m = mul(e, gain), x = l1[2 * i], y = l1[2 * i + 1];
        out[2 * i] = mul(x, m);
        out[2 * i + 1] = stereo ? mul(y, m) : out[2 * i];
        if (i % 4 == 3) e = fmac(sub(level, e), rate, e);
    }
    env_ = e;
    g[0] = gain;
}

float XtMod::lineAt(int base, int i) const {
    const long a = (long)base + i;
    return a >= 0 && a < 2 * XtModShared::kTones * XtModShared::kLine ? shared_->line[a] : 0.0f;
}

// One channel: m the modulator, x the input, already in its line at w_.  The firmware's
// ints wrap at 32 bits; only a modulator far past anything a voice makes gets near that.
float XtMod::fmTap(int base, float m, float x, float a, float b, float c) const {
    const float d = mul(mul(add(m, K(0x4effffff)), a), K(0x33f80000));
    const int n = ftrc(d);
    const float f = sub(d, flt(n));
    int r8 = (int)((uint32_t)w_ - (uint32_t)n), r9 = (int)((uint32_t)r8 - 1u);
    if (r8 < 0) r8 += XtModShared::kLine;
    if (r9 < 0) r9 += XtModShared::kLine;
    return mul(add(add(mul(lineAt(base, r9), f), mul(lineAt(base, r8), sub(1.0f, f))), mul(x, b)), c);
}

void XtMod::fm(float* out, const float* l1, const float* l2) {
    const float da = mul(sub(t[0], g[0]), kModStep), db = mul(sub(t[1], g[1]), kModStep), dc = mul(sub(t[2], g[2]), K(0x4effffff));
    float a = g[0], b = g[1], c = g[2];
    for (int i = 0; i < 32; ++i) {
        const float x = l1[2 * i];
        if (++w_ >= XtModShared::kLine) w_ = 0;
        shared_->line[lineL + w_] = x;
        const float v = fmTap(lineL, l2[2 * i], x, a, b, c);
        out[2 * i] = out[2 * i + 1] = v;
        a = add(a, da);
        b = add(b, db);
        c = add(c, dc);
    }
    g[0] = a;
    g[1] = b;
    g[2] = c;
}

void XtMod::fmStereo(float* out, const float* l1, const float* l2) {
    const float da = mul(sub(t[0], g[0]), kModStep), db = mul(sub(t[1], g[1]), kModStep), dc = mul(sub(t[2], g[2]), K(0x4effffff));
    float a = g[0], b = g[1], c = g[2];
    for (int i = 0; i < 32; ++i) {
        const float x = l1[2 * i], y = l1[2 * i + 1];
        if (++w_ >= XtModShared::kLine) w_ = 0;
        shared_->line[lineL + w_] = x;
        shared_->line[lineR + w_] = y;
        out[2 * i] = fmTap(lineL, l2[2 * i], x, a, b, c);
        out[2 * i + 1] = fmTap(lineR, l2[2 * i + 1], y, a, b, c);
        a = add(a, da);
        b = add(b, db);
        c = add(c, dc);
    }
    g[0] = a;
    g[1] = b;
    g[2] = c;
}

XtAnalogBlock xtAnalogBlock(const XtAnalogParams& p, int key, int pitch10, int waveGainDb, float velFat, float velPw, bool osc2, const XtAnalogMod& m) {
    XtAnalogBlock b;
    const int dk = key - 60;
    b.code = xtAnalogCode(p.wave);
    b.impact = div(mul(flt(p.impact & 0xff), 4.0f), 40.0f);
    if (sys(kAliasCancel) && (p.wave <= 1 || p.wave >= 11))                   // SUPER-SAW, FEEDBACK-OSC and X-MOD take the Saw's
        b.slope = div(flt((uint16_t)sys(p.wave == 1 ? kSquSlope : kSawSlope)), 100.0f);
    if (p.wave == 11) {   // SUPER-SAW (0x894e2500)
        constexpr float kDet = K(0x3ca00193), kMix = K(0x3e7e0221);
        b.pw = ssDetuneCurve(p.pw, p.pwKf * 10, dk, m.pw, m.b1 - m.b0);
        b.pwEnv = mul(mul(sq63(p.pwEnv), kDet), velPw);
        b.pwLfo = mul(sq63(clampi((int16_t)p.pwLfo, -63, 63)), kDet);
        b.fat = ssMixCurve(p.detune, p.fatKf * 10, dk, m.fat);
        b.fatEnv = mul(mul(sq63(p.fatEnv), kMix), velFat);
        b.fatLfo = mul(sq63(clampi((int16_t)p.fatLfo, -63, 63)), kMix);
    } else if (p.wave == 12) {   // FEEDBACK-OSC (0x894e22c0)
        b.pw = fbTapCurve(p.pw, p.pwKf * 10, dk, m.pw, m.b1 - m.b0);
        b.pwEnv = mul(mul(sq63(p.pwEnv), 0.5f), velPw);
        b.pwLfo = mul(sq63(clampi((int16_t)p.pwLfo, -63, 63)), 0.5f);
        b.fat = fbLevelCurve(p.detune, p.fatKf * 10, dk, m.fat);
        b.fatEnv = mul(sq63(p.fatEnv), velFat);
        b.fatLfo = sq63(clampi((int16_t)p.fatLfo, -63, 63));
    } else if (p.wave == 13) {   // X-MOD (0x894e208a): OSC 2's has no depth
        b.pw = b.pwEnv = b.pwLfo = 0.0f;
        if (!osc2) {
            b.pw = xmDepthCurve(p.pw, p.pwKf * 10, dk, m.pw, m.b1 - m.b0);
            b.pwEnv = mul(sq63(p.pwEnv), velPw);
            b.pwLfo = sq63(clampi((int16_t)p.pwLfo, -63, 63));
        }
        b.fat = fatCurve(p.fat, p.fatKf * 10, dk, m.fat);
        b.fatEnv = mul(sq63(p.fatEnv), velFat);
        b.fatLfo = sq63(clampi((int16_t)p.fatLfo, -63, 63));
    } else {
        b.pw = pwCurve(p.pw, p.pwKf * 10, dk, m.pw, m.b0, m.b1);
        b.pwEnv = mul(sq63(p.pwEnv), velPw);
        b.pwLfo = sq63(clampi((int16_t)p.pwLfo, -63, 63));
        if (p.subOctave != 0 && p.wave <= 10) {   // 0x894e288c
            b.subOn = 1.0f;
            b.fat = add(subDetuneCurve(p.detune, p.fatKf * 10, dk, m.fat), p.subOctave == 1 ? -2.0f : p.subOctave == 2 ? -1.0f : 0.0f);
            b.fatEnv = mul(div(subCents(flt((int16_t)p.fatEnv)), 1200.0f), velFat);
            b.fatLfo = div(subCents(flt(clampi((int16_t)p.fatLfo, -63, 63))), 1200.0f);
        } else {
            b.fat = fatCurve(p.fat, p.fatKf * 10, dk, m.fat);
            b.fatEnv = mul(sq63(p.fatEnv), velFat);
            b.fatLfo = sq63(clampi((int16_t)p.fatLfo, -63, 63));
        }
    }
    b.subLevel = div(flt(T.level[p.subLevel & 0x7f]), 32768.0f);
    b.gain = mul(waveLevel(p.wave, pitch10), xtOscWaveGainFactor(waveGainDb));
    b.tone = flt((uint8_t)sys(p.wave == 10 ? kLaSquTone : kLaSawTone));
    b.toneKf = flt((uint8_t)sys(p.wave == 10 ? kLaSquToneKf : kLaSawToneKf));
    return b;
}

// Fat's and the Pulse Width's targets, from the block and the envelope and
// LFO outputs (the note-on's default case 0x89504e80, the update's 0x89505590)
void XtAnalogOsc::shape(const XtAnalogBlock& b, float fatEnv, float pwEnv, float lfo, bool on) {
    const float fat = clamp01(fmac(lfo, b.fatLfo, fmac(fatEnv, b.fatEnv, b.fat)));
    const float half = sub(kHalf, mul(fat, kHalf));
    if (on) {
        fatT = fatC = half;
        if (!(fatT > kFatMin)) fatT = fatC = kFatFloor;
    } else {
        fatT = fmac(sub(half, fatT), K(0x3f333333), fatT);                      // 70% of the way
        if (!(fatT > kFatMin)) fatT = kFatFloor;
    }
    const float pw = clamp01(fmac(lfo, b.pwLfo, fmac(pwEnv, b.pwEnv, b.pw)));
    float x = fmac(pw, kPwSpan, kPwLo);
    switch (code) {
    case 0: case 1:   // HQ-SAW, HQ-SQUARE: as is; the note-on clears the integrator (0x895060d0)
        if (on) { hy = 0.0f; hs = 0; }
        break;
    case 2: {   // SAW: folded to the upper half, widened by the Slope at the pitch
        if (kHalf > x) x = sub(1.0f, x);
        const float s = mul(mul(ratio_, b.slope), K(0x3c23d709));             // 0.01, a unit below
        x = add(x, s);
        const float top = sub(1.0f, s);
        if (x > top) x = top;
        break;
    }
    case 3: {   // SQUARE: the edge's half-width, by the Slope and a step of the pitch
        const float r = ratio_;
        float f = 0.0f;
        if (!(K(0x3f6411ef) > r)) {                                            // 2^(−2/12)
            if (1.0f > r) f = K(0x3d4ccccd);
            else if (K(0x3f879c7c) > r) f = K(0x3dcccccd);                     // 2^(1/12)
            else if (K(0x3fa14518) > r) f = K(0x3e19999a);                     // 2^(4/12)
            else if (K(0x3fd744fc) > r) f = K(0x3e4ccccd);                     // 2^(9/12)
            else f = 0.25f;
        }
        edge_ = mul(mul(b.slope, mul(r, f)), K(0x3ba377ed));                   // 220/44100, a unit below the phase's
        break;
    }
    case 4: case 6:   // TRIANGLE, SINE: halved
        x = mul(x, kHalf);
        break;
    case 8: {   // NOISE: the hold, 1 + 30·|1 − 2x| samples, as a byte
        const float d = sub(1.0f, mul(x, 2.0f));
        int n = kHalf > x ? ftrc(fmac(d, 30.0f, 1.0f)) : ftrc(sub(1.0f, mul(d, 30.0f)));
        n = (int8_t)n;
        if (on && n == 0) n = 1;                                               // the note-on's, not the update's
        hold = n;
        break;
    }
    default:    // RAMP, JUNO: as is
        break;
    }
    pwT = x;
    if (on) pwC = x;
}

// LA-SQUARE's and LA-SAW's targets (0x89505950, from the note-on and the
// update).  The gain and the shape's targets are per sample, the routine's
// moves being x·0.96875 + target and x·0.998 + target.  The Tone is a corner:
// 156·2^(7·Tone/127) × (1 + the Tone KF's factor·(ratio·2^(9/12) − 1)), at
// most 20 kHz and at least twice the wave's frequency.
void XtAnalogOsc::laShape(const XtAnalogBlock& b, float gain, float fatEnv, float pwEnv, float lfo) {
    const float fat = clamp01(fmac(lfo, b.fatLfo, fmac(fatEnv, b.fatEnv, b.fat)));
    float half = sub(kHalf, mul(fat, kHalf));
    if (!(half > kFatMin)) half = kFatFloor;
    const float x = fmac(clamp01(fmac(lfo, b.pwLfo, fmac(pwEnv, b.pwEnv, b.pw))), kPwSpan, kPwLo);
    const float r = ratio_;
    const float hz = mul(r, code == 9 ? 440.0f : 220.0f);
    laInc = mul(r, code == 9 ? K(0x3ba377ed) : K(0x3b2377ed));
    const float corner = mul(xtCosmExpf(mul(mul(div(b.tone, 127.0f), 7.0f), K(0x3f317219))), 156.0f);   // × the firmware's logf(2)
    float c = mul(fmac(T.toneKf[ftrc(b.toneKf)], fmac(r, K(0x3fd744fc), -1.0f), 1.0f), corner);
    float m = kHalf;
    if (c > 20000.0f) {
        m = div(hz, 20000.0f);
        c = 20000.0f;
    } else {
        const float two = mul(hz, 2.0f);
        if (two > c) c = two;
        else m = div(hz, c);
    }
    gainT = mul(-gain, K(0x4c800000));                                          // 2^26: the sign, and 2^31/32
    pwT = mul(withinM(x, m), kFatFloor);
    fatT = mul(half, kFatFloor);
    qT = mul(div(c, hz), kFatFloor);
}

// The LA waveforms' note-on (0x89504bf6): the current values from the targets,
// the phases from Fat and Impact.  It reads +0x20c, which nothing writes (0):
// the Pulse Width within 0…1, as it is, and ½.
void XtAnalogOsc::laNoteOn(const XtAnalogBlock& b, float gain, float gainStart, float fatEnv, float pwEnv, float lfo) {
    laShape(b, gain, fatEnv, pwEnv, lfo);
    gainC = mul(-gainStart, kFull31);
    pwC = div(pwT, kFatFloor);
    fatC = div(fatT, kFatFloor);
    qC = div(qT, kFatFloor);
    float p = 0.25f;
    if (1.0f > imp) p = fmac(fmac(pwC, kHalf, kHalf), fatC, mul(p, imp));
    if (0.0f > p || p > 1.0f) p = 0.0f;
    ph = p;
    const float z = fmac(sub(mul(fmac(kHalf, kHalf, kHalf), fatC), p), 4.0f, 1.0f);
    ph2 = z > 1.0f ? add(z, -2.0f) : z;
}

// SUPER-SAW's targets (0x89505c90): the spread from the Pulse Width's terms,
// the side saws' level from Fat's
void XtAnalogOsc::ssShape(const XtAnalogBlock& b, float fatEnv, float pwEnv, float lfo) {
    const float det = fmac(lfo, b.pwLfo, fmac(pwEnv, b.pwEnv, b.pw));
    ssDetT = K(0x387fda3f) > det ? K(0x387fda3f) : (det > K(0x3ca0817f) ? K(0x3ca0817f) : det);
    const float mix = fmac(lfo, b.fatLfo, fmac(fatEnv, b.fatEnv, b.fat));
    ssMixT = K(0x3c47ffde) > mix ? K(0x3c47ffde) : (mix > K(0x3e854110) ? K(0x3e854110) : mix);
}

// SUPER-SAW's note-on (0x89505bc0): the six side saws start 0.1 apart from a
// counter all voices share (0x8987c894), which moves on by 0.6
void XtAnalogOsc::ssNoteOn(const XtAnalogBlock& b, float fatEnv, float pwEnv, float lfo, XtAnalogShared& shared) {
    ssShape(b, fatEnv, pwEnv, lfo);
    pwT = pwC = mul(mul(ratio_, b.slope), K(0x3c23d709));
    ssDetC = ssDetT;
    ssMixC = ssMixT;
    float x = shared.superSaw;
    auto next = [&] {
        x = add(x, K(0x3dcccccd));
        if (!(1.0f > x)) x = add(x, -1.0f);
    };
    for (float& p : ss) { p = x; next(); }
    shared.superSaw = x;
}

// FEEDBACK-OSC's targets (0x895054c0): the second tap's place and level
void XtAnalogOsc::fbShape(const XtAnalogBlock& b, float fatEnv, float pwEnv, float lfo) {
    const float t = fmac(lfo, b.pwLfo, fmac(pwEnv, b.pwEnv, b.pw));
    ssDetT = 0.0f > t ? 0.0f : (t > kHalf ? kHalf : t);
    ssMixT = clamp01(fmac(lfo, b.fatLfo, fmac(fatEnv, b.fatEnv, b.fat)));
}

// FEEDBACK-OSC's note-on (0x89504d30): one of the eighteen delay lines, the
// first free (0x895049f0) or the first if none is, cleared (0x895049c0).
void XtAnalogOsc::fbNoteOn(const XtAnalogBlock& b, float fatEnv, float pwEnv, float lfo, XtAnalogShared& shared) {
    fbShape(b, fatEnv, pwEnv, lfo);
    pwT = pwC = mul(mul(ratio_, b.slope), K(0x3c23d709));
    ssDetC = ssDetT;
    ssMixC = ssMixT;
    fbZ = 0.0f;
    fbW = 0;
    fbSlot = 0;
    for (int i = 0; i < XtAnalogShared::kLines; ++i)
        if (!shared.lineUsed[i]) { shared.lineUsed[i] = 1; fbSlot = i; break; }
    shared_ = &shared;
    std::memset(shared.line[fbSlot], 0, XtAnalogShared::kLineLen);
}

// X-MOD's targets (0x89505f10, the note-on's first step and the update): the
// depth within 0…1; Fat at once, no 70%.
void XtAnalogOsc::xmShape(const XtAnalogBlock& b, float fatEnv, float pwEnv, float lfo) {
    ssDetT = clamp01(fmac(lfo, b.pwLfo, fmac(pwEnv, b.pwEnv, b.pw)));
    const float fat = clamp01(fmac(lfo, b.fatLfo, fmac(fatEnv, b.fatEnv, b.fat)));
    fatT = sub(kHalf, mul(fat, kHalf));
    if (!(fatT > kFatMin)) fatT = kFatFloor;
}
// X-MOD's note-on (0x89505ec0): the Pulse Width is fixed by the pitch, ½ + the
// Slope's width.
void XtAnalogOsc::xmNoteOn(const XtAnalogBlock& b, float fatEnv, float pwEnv, float lfo) {
    xmShape(b, fatEnv, pwEnv, lfo);
    pwT = pwC = fmac(mul(ratio_, b.slope), K(0x3c23d709), kHalf);
    ssDetC = ssDetT;
    fatC = fatT;
}

void XtAnalogOsc::release() {
    if (fbSlot >= 0 && shared_) shared_->lineUsed[fbSlot] = 0;
    fbSlot = -1;
}

// The targets with the sub oscillator on (0x89506bf0, the note-on's first step
// and the update).  The second wave's pitch is 2^(octaves) against the first's.
// Each wave's Pulse Width is kept off its ends by a share of its own frequency;
// that share, and each waveform's steps, by the routine.
void XtAnalogOsc::subShape(const XtAnalogBlock& b, float gain, float fatEnv, float pwEnv, float lfo) {
    fatT = xtCosmExpf(mul(fmac(lfo, b.fatLfo, fmac(fatEnv, b.fatEnv, b.fat)), K(0x3f317219)));   // powf(2, x)
    const float sr = fatT;
    const float w = clamp01(fmac(lfo, b.pwLfo, fmac(pwEnv, b.pwEnv, b.pw)));
    if (code <= 1 || code == 8) {       // HQ-SAW, HQ-SQUARE, NOISE: their own routines, no second wave
        gainT = gain;
        pwT = w;
        if (code == 8) {
            const float d = sub(1.0f, mul(w, 2.0f));
            int n = kHalf > w ? ftrc(fmac(d, 30.0f, 1.0f)) : ftrc(sub(1.0f, mul(d, 30.0f)));
            n = (int8_t)n;
            hold = n == 0 ? 1 : n;
        }
        return;
    }
    constexpr float kInc = K(0x3ba377ed), kFs = 44100.0f;
    gainT = mul(gain, K(0x4c800000));                                           // 2^26
    lvlT = mul(b.subLevel, kFatFloor);
    const float r = mul(ratio_, 2.0f);
    auto steps = [&](float a) { laInc = mul(a, kInc); subInc = mul(mul(a, sr), kInc); };
    switch (code) {
    case 3: case 7: {   // SQUARE, JUNO: the steepness' targets too
        const float f = mul(r, 440.0f), f2 = mul(f, 2.0f), g2 = mul(mul(sr, f), 2.0f);
        pwT = mul(withinM(w, mul(div(f2, kFs), 0.25f)), kFatFloor);
        swT = mul(withinM(w, mul(div(g2, kFs), 0.25f)), kFatFloor);
        steps(r);
        sqT = mul(div(kFs, f2), K(0x3c03126f));
        sq2T = mul(div(kFs, g2), K(0x3c03126f));
        break;
    }
    case 4: case 6: {   // TRIANGLE, SINE
        const float f = mul(r, 880.0f);
        pwT = mul(withinM(w, mul(div(f, kFs), 0.25f)), kFatFloor);
        swT = mul(withinM(w, mul(div(mul(sr, f), kFs), 0.25f)), kFatFloor);
        steps(r);
        break;
    }
    case 5: {   // RAMP: the last segment's width too
        const float f = mul(r, 440.0f), e1 = div(mul(f, 2.0f), kFs), e2 = div(mul(mul(sr, f), 2.0f), kFs);
        pwT = mul(withinM(w, mul(e1, 0.125f)), kFatFloor);
        swT = mul(withinM(w, mul(e2, 0.125f)), kFatFloor);
        steps(r);
        rampK = mul(e1, 0.0625f);
        rampK2 = mul(e2, 0.0625f);
        break;
    }
    case 9: case 10: {   // LA-SQUARE, LA-SAW: the Tone's corner for each wave, as the plain ones
        const float a = code == 10 ? mul(r, kHalf) : r;
        const float tk = T.toneKf[ftrc(b.toneKf)];
        laInc = mul(a, kInc);
        const float ar = mul(a, sr), hz = mul(a, 440.0f);
        subInc = mul(ar, kInc);
        const float corner = mul(xtCosmExpf(mul(mul(div(b.tone, 127.0f), 7.0f), K(0x3f317219))), 156.0f);
        float c = mul(fmac(tk, code == 10 ? fmac(a, K(0x3fd744fc), -1.0f) : fmac(a, K(0x3f5744fc), -1.0f), 1.0f), corner);
        if (c > 20000.0f) c = 20000.0f;
        float m = kHalf;
        if (hz > c) c = hz;
        else m = div(mul(a, 220.0f), c);
        const float q1 = mul(div(c, hz), 2.0f);
        float c2 = mul(fmac(tk, fmac(ar, K(0x3fd744fc), -1.0f), 1.0f), corner);
        if (c2 > 20000.0f) c2 = 20000.0f;
        float m2 = kHalf;
        const float t = mul(sr, hz);
        if (hz > c2) c2 = hz;
        else m2 = div(t, c2);
        const float q2 = mul(div(c2, t), 2.0f);
        pwT = mul(withinM(w, m), kFatFloor);
        swT = mul(withinM(w, m2), kFatFloor);
        qT = mul(q1, kFatFloor);
        q2T = mul(q2, kFatFloor);
        break;
    }
    default: {   // SAW: from |w − ½|
        const float f = mul(r, 880.0f), x = std::fabs(add(w, -0.5f));
        steps(r);
        pwT = mul(withinM(x, mul(div(f, kFs), K(0x3eb33332))), kFatFloor);
        swT = mul(withinM(x, mul(div(mul(sr, f), kFs), K(0x3eb33332))), kFatFloor);
        break;
    }
    }
}

// The note-on (0x89506700): the current values from the targets; Impact scales
// the phase a second time; each waveform's start; the second phase in step.
// It reads +0x20c and +0x214 as limits, which nothing writes (0), and +0x208,
// which a RAMP note left on the voice.
void XtAnalogOsc::subNoteOn(const XtAnalogBlock& b, float gain, float gainStart, float fatEnv, float pwEnv, float lfo) {
    subShape(b, gain, fatEnv, pwEnv, lfo);
    gainC = mul(gainStart, kFull31);
    fatC = fatT;
    pwC = div(pwT, kFatFloor);
    swC = div(swT, kFatFloor);
    lvlC = div(lvlT, K(0x3d000000));
    float p = ph;
    if (1.0f > imp) p = mul(p, imp);
    auto steep = [&] { sqC = div(sqT, kFatFloor); sq2C = div(sq2T, kFatFloor); };
    switch (code) {
    case 0: case 1:
        hy = 0.0f;
        hs = 0;
        [[fallthrough]];
    case 8:
        gainC = gainStart;
        pwC = pwT;
        ph = 0.0f > p || p > 1.0f ? 0.0f : p;
        return;
    case 3:
        steep();
        p = add(fmac(withinM(pwC, rampK), kHalf, p), kHalf);
        break;
    case 5:
        p = add(p, 0.0f);
        break;
    case 7:
        steep();
        p = add(p, 0.0f);
        break;
    case 9: case 10: {
        qC = div(qT, kFatFloor);
        q2C = div(q2T, kFatFloor);
        float x = add(fmac(withinM(pwC, 0.0f), kHalf, p), kHalf);
        if (0.0f > x || x > 1.0f) x = 0.0f;
        ph = x;
        sph = mul(fatT, x);
        ph2 = fmac(sub(0.25f, x), 2.0f, 2.0f);
        ph3 = fmac(sub(0.25f, sph), 2.0f, 2.0f);
        if (ph2 > 1.0f) ph2 = add(ph2, -2.0f);
        if (ph3 > 1.0f) ph3 = add(ph3, -2.0f);
        return;
    }
    default:
        p = fmac(withinM(pwC, rampK), kHalf, p);
        break;
    }
    if (0.0f > p || p > 1.0f) ph = sph = 0.0f;
    else { ph = p; sph = mul(fatT, p); }
}

void XtAnalogOsc::noteOn(const XtAnalogBlock& b, float ratio, float gain, float gainStart, float fatEnv, float pwEnv, float lfo, XtAnalogShared& shared) {
    code = b.code;
    subOn_ = b.subOn != 0.0f;
    ratio_ = ratio;
    gainT = gain;
    gainC = gainStart;
    fl = 0;
    imp = b.impact;
    dec = xtCosmExpf(mul(kImpactLog, div(ratio_, kImpactPeriod)));            // powf(3.05185e-5, ratio/100.227)
    if (1.0f > imp) ph = mul(ph, imp);
    if (ph > 1.0f || 0.0f > ph) ph = 0.0f;
    if (subOn_) subNoteOn(b, gain, gainStart, fatEnv, pwEnv, lfo);
    else if (code == 9 || code == 10) laNoteOn(b, gain, gainStart, fatEnv, pwEnv, lfo);
    else if (code == 11) ssNoteOn(b, fatEnv, pwEnv, lfo, shared);
    else if (code == 12) fbNoteOn(b, fatEnv, pwEnv, lfo, shared);
    else if (code == 13) xmNoteOn(b, fatEnv, pwEnv, lfo);
    else shape(b, fatEnv, pwEnv, lfo, true);
}

void XtAnalogOsc::update(const XtAnalogBlock& b, float ratio, float gain, float fatEnv, float pwEnv, float lfo) {
    ratio_ = ratio;
    gainT = gain;
    if (subOn_) subShape(b, gain, fatEnv, pwEnv, lfo);
    else if (code == 9 || code == 10) laShape(b, gain, fatEnv, pwEnv, lfo);
    else if (code == 11) ssShape(b, fatEnv, pwEnv, lfo);
    else if (code == 12) fbShape(b, fatEnv, pwEnv, lfo);
    else if (code == 13) xmShape(b, fatEnv, pwEnv, lfo);
    else shape(b, fatEnv, pwEnv, lfo, false);
}

int XtAnalogOsc::breakpoints(float* p) const {
    const float a = fatC, w = pwC;
    switch (code) {
    case 2: {
        float d = sub(kHalf, w);
        if (0.0f > d) d = add(d, 1.0f);
        const float ad = mul(a, d);
        p[0] = ad; p[1] = a; p[2] = sub(add(a, d), ad);
        return 3;
    }
    case 3: {
        const float s = edge_, pa = mul(w, a), bb = sub(add(a, w), pa);
        p[0] = s; p[1] = sub(pa, s); p[2] = add(pa, s); p[3] = sub(a, s); p[4] = add(a, s); p[5] = sub(bb, s); p[6] = add(bb, s);
        p[7] = sub(1.0f, s);
        return 8;
    }
    case 4: {
        const float ap = mul(a, w), e9 = sub(a, ap);
        p[0] = ap; p[1] = e9; p[2] = a; p[3] = add(w, e9); p[4] = add(sub(1.0f, w), ap);
        return 5;
    }
    case 5: {
        const float ap = mul(w, a);
        p[0] = ap; p[1] = a; p[2] = sub(add(a, w), ap);
        return 3;
    }
    case 6: {
        const float ap = mul(a, w), a2 = mul(kHalf, a), d4 = sub(w, ap);
        p[0] = ap; p[1] = a2; p[2] = sub(a, ap); p[3] = a; p[4] = add(d4, a); p[5] = add(kHalf, a2); p[6] = sub(1.0f, d4);
        return 7;
    }
    case 7: {
        const float h1 = mul(add(1.0f, a), kHalf), a2 = mul(a, kHalf), q0 = mul(a2, w), q1 = mul(sub(h1, a), w);
        p[0] = sub(a2, q0); p[1] = a2; p[2] = sub(a, q0); p[3] = a; p[4] = sub(h1, q1); p[5] = h1; p[6] = sub(1.0f, q1);
        return 7;
    }
    case 0: case 1: {   // in the phase's units: the window's edges ±Pc, and HQ-SAW's wrap or HQ-SQUARE's turns
        const HqFrame h = hqFrame();
        p[0] = h.pc; p[1] = -h.pc;
        if (code == 0) { p[2] = h.p; return 3; }
        p[2] = h.l1; p[3] = -h.l2;
        return 4;
    }
    case 9: case 10:   // the half cycles' turn, and the sample that lands on 1
        p[0] = fatC;
        p[1] = sub(1.0f, laInc);
        return 2;
    case 13: {
        float d = sub(kHalf, w);
        if (0.0f > d) d = add(d, 1.0f);
        const float ad = mul(a, d);
        p[0] = ad; p[1] = a; p[2] = fmac(sub(1.0f, a), d, a);
        return 3;
    }
    case 11: case 12:  // the sample that lands on 1, and the slope's turn
        p[0] = sub(1.0f, mul(ratio_, K(0x3c2377ed)));
        p[1] = pwT;
        return 2;
    default:
        return 0;
    }
}

uint32_t XtAnalogOsc::process(float* lr, uint32_t sync, float* mod) {
    if (subOn_) switch (code) {
    case 2: return subPeak(lr, sync, false, false);
    case 3: return subSquare(lr, sync);
    case 4: return subPeak(lr, sync, true, false);
    case 5: return subRamp(lr, sync);
    case 6: return subPeak(lr, sync, true, true);
    case 7: return subJuno(lr, sync);
    case 9: return subLaSquare(lr, sync);
    case 10: return subLaSaw(lr, sync);
    default: break;       // HQ-SAW, HQ-SQUARE, NOISE: their own routines
    }
    switch (code) {
    case 0: return hqSaw(lr, sync);
    case 1: return hqSquare(lr, sync);
    case 3: return square(lr, sync);
    case 4: return triangle(lr, sync);
    case 5: return ramp(lr, sync);
    case 6: return sine(lr, sync);
    case 7: return juno(lr, sync);
    case 8: return noise(lr);
    case 9: return laSquare(lr, sync);
    case 10: return laSaw(lr, sync);
    case 11: return superSaw(lr, sync);
    case 12: return feedbackOsc(lr, sync);
    case 13: return xMod(lr, sync, mod);
    default: return saw(lr, sync);
    }
}

// The routines share their frame: a = the Fat value (+0x1c4, ½ at Fat 0),
// p = the Pulse Width (+0x1cc), and a phase of 0…1 holding two cycles, the
// first over 0…a.  Each sample: a set sync bit resets the phase; the wave
// y, then ((y + Impact)·gain)·(2^31 − 128) on L and R; the phase steps by
// ratio·220/44100 and wraps; the gain moves 1/32 toward its target, Impact
// by its decay; the half-cycle flags (1 in the first cycle, 2 in the
// second) collect, and both seen set the sample's bit in the returned mask.
// Once a block Fat and PW move 1/32 toward their targets.
constexpr float kStep = K(0x3d000000);     // 1/32
constexpr float kLaMove = K(0x3f7f7ced);   // 0.998, the LA waveforms' moves a sample

inline void XtAnalogOsc::moveShape() {
    fatC = fmac(kStep, sub(fatT, fatC), fatC);
    pwC = fmac(kStep, sub(pwT, pwC), pwC);
}

// SAW (0x89508c20).  d = ½ − p (+1 and the wave inverted when negative); the
// breakpoints a·d, a and b = a + d − a·d; the wave rises over 0…a·d and
// a…b and falls over a·d…a and b…1, each segment −1…+1.
uint32_t XtAnalogOsc::saw(float* lr, uint32_t sync) {
    float d = sub(kHalf, pwC), sign = 1.0f;
    if (0.0f > d) { d = add(d, 1.0f); sign = -1.0f; }
    const float a = fatC, ad = mul(a, d), bb = sub(add(a, d), ad);
    const float kb1 = div(2.0f, sub(bb, 1.0f)), kba = div(2.0f, sub(bb, a)), kad = div(2.0f, sub(ad, a)), k0 = div(2.0f, ad);
    const float inc = mul(ratio_, kPhaseInc);
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = 0.0f;
        float y;
        if (!(bb > ph)) { y = mul(sub(ph, 1.0f), kb1); fl |= 2; }
        else if (!(a > ph)) { y = mul(sub(ph, a), kba); fl |= 2; }
        else {
            fl |= 1;
            y = ad > ph ? mul(ph, k0) : mul(sub(ph, a), kad);
        }
        y = sub(y, 1.0f);
        ph = add(ph, inc);
        if (fl == 3) { fl = 0; wrap |= bit; }
        y = mul(y, sign);
        if (!(1.0f > ph)) ph = sub(ph, 1.0f);
        y = mul(mul(add(y, imp), gainC), kFull);
        lr[2 * i] = lr[2 * i + 1] = y;
        gainC = fmac(kStep, sub(gainT, gainC), gainC);
        imp = mul(imp, dec);
        bit <<= 1;
    }
    moveShape();
    return wrap;
}

// SQUARE (0x89508aa0).  Breakpoints p·a, a and b = a + p − p·a: −1 up to
// p·a, +1 to a, −1 to b, +1 to 1; each edge a ramp over ±s around it (s the
// edge half-width, +0x1e0), the one at 0/1 split across the wrap.
uint32_t XtAnalogOsc::square(float* lr, uint32_t sync) {
    const float s = edge_, ks = div(1.0f, s);
    const float a = fatC, p = pwC, pa = mul(p, a), bb = sub(add(a, p), pa);
    const float e0 = sub(pa, s), e1 = add(pa, s), e2 = sub(a, s), e3 = add(a, s), e4 = sub(bb, s), e5 = add(bb, s), e6 = sub(1.0f, s);
    const float inc = mul(ratio_, kPhaseInc);
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = 0.0f;
        float y;
        if (s > ph) { y = mul(-ph, ks); fl |= 1; }
        else if (e0 > ph) { y = -1.0f; fl |= 1; }
        else if (e1 > ph) { y = mul(sub(ph, pa), ks); fl |= 1; }
        else if (e2 > ph) { y = 1.0f; fl |= 1; }
        else if (e3 > ph) { y = mul(sub(a, ph), ks); fl |= 2; }
        else if (e4 > ph) { y = -1.0f; fl |= 2; }
        else if (e5 > ph) { y = mul(sub(ph, bb), ks); fl |= 2; }
        else if (e6 > ph) { y = 1.0f; fl |= 2; }
        else { y = mul(sub(1.0f, ph), ks); fl |= 2; }
        y = mul(mul(add(y, imp), gainC), kFull);
        lr[2 * i] = lr[2 * i + 1] = y;
        imp = mul(imp, dec);
        gainC = fmac(sub(gainT, gainC), kStep, gainC);
        ph = add(ph, inc);
        if (!(1.0f > ph)) ph = sub(ph, 1.0f);
        if (fl == 3) { fl = 0; wrap |= bit; }
        bit <<= 1;
    }
    moveShape();
    return wrap;
}

// TRIANGLE (0x895094c0), p halved.  Each cycle rises 0…1, falls 1…−1 and
// rises −1…0: the first over 0…a·p, …a − a·p, …a; the second over
// a…p + a − a·p, …1 − p + a·p, …1.
uint32_t XtAnalogOsc::triangle(float* lr, uint32_t sync) {
    const float a = fatC, p = pwC, ap = mul(a, p);
    const float k8 = div(1.0f, ap), k4 = div(1.0f, sub(p, ap));
    const float e9 = sub(a, ap), e10 = add(p, e9), e11 = add(sub(1.0f, p), ap);
    const float k12 = div(2.0f, sub(e10, e11)), k16 = div(2.0f, sub(ap, e9));
    const float inc = mul(ratio_, kPhaseInc);
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = 0.0f;
        float y;
        if (!(e11 > ph)) { y = mul(sub(ph, 1.0f), k4); fl |= 2; }
        else if (!(e10 > ph)) { y = sub(mul(sub(ph, e11), k12), 1.0f); fl |= 2; }
        else if (!(a > ph)) { y = mul(sub(ph, a), k4); fl |= 2; }
        else if (!(e9 > ph)) { y = mul(sub(ph, a), k8); fl |= 1; }
        else if (!(ap > ph)) { y = sub(mul(sub(ph, e9), k16), 1.0f); fl |= 1; }
        else { y = mul(ph, k8); fl |= 1; }
        y = add(y, imp);
        if (fl == 3) { fl = 0; wrap |= bit; }
        y = mul(mul(y, gainC), kFull);
        lr[2 * i] = lr[2 * i + 1] = y;
        gainC = fmac(kStep, sub(gainT, gainC), gainC);
        ph = add(ph, inc);
        bit <<= 1;
        imp = mul(imp, dec);
        if (!(1.0f > ph)) ph = sub(ph, 1.0f);
    }
    moveShape();
    return wrap;
}

// SINE (0x89509030), p halved: TRIANGLE's frame with each quarter a
// parabola, x·(2 − x) toward a peak and x·(x + 2) toward a trough (x the
// quarter's −1…1), the peaks at a·p and p + a − a·p, the zero crossings at
// a/2 and ½ + a/2.
uint32_t XtAnalogOsc::sine(float* lr, uint32_t sync) {
    const float a = fatC, p = pwC, ap = mul(a, p);
    const float k8 = div(1.0f, ap), a2 = mul(kHalf, a), e8 = sub(a, ap), d4 = sub(p, ap);
    const float e9 = add(d4, a), e10 = add(kHalf, a2), e11 = sub(1.0f, d4), k4 = div(1.0f, d4);
    const float d12 = sub(ap, a2), k12 = div(1.0f, d12);
    const float d16 = sub(p, add(kHalf, d12)), k16 = div(1.0f, d16);
    const float k20 = div(1.0f, sub(sub(add(d16, a), a2), a2));               // d16 again, by another sum
    const float inc = mul(ratio_, kPhaseInc);
    uint32_t bit = 1, wrap = 0;
    auto up = [](float x) { return mul(add(x, 2.0f), x); };
    auto down = [](float x) { return mul(add(-x, 2.0f), x); };
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = 0.0f;
        float y;
        if (!(e11 > ph)) { y = up(mul(sub(ph, 1.0f), k4)); fl |= 2; }
        else if (!(e10 > ph)) { y = up(mul(sub(ph, e10), k16)); fl |= 2; }
        else if (!(e9 > ph)) { y = down(mul(sub(ph, e10), k20)); fl |= 2; }
        else if (!(a > ph)) { y = down(mul(sub(ph, a), k4)); fl |= 2; }
        else if (!(e8 > ph)) { y = up(mul(sub(ph, a), k8)); fl |= 1; }
        else if (!(a2 > ph)) { y = up(mul(sub(ph, a2), k12)); fl |= 1; }
        else if (!(ap > ph)) { y = down(mul(sub(ph, a2), k12)); fl |= 1; }
        else { y = down(mul(ph, k8)); fl |= 1; }
        y = mul(mul(add(y, imp), gainC), kFull);
        lr[2 * i] = lr[2 * i + 1] = y;
        gainC = fmac(kStep, sub(gainT, gainC), gainC);
        ph = add(ph, inc);
        if (fl == 3) { fl = 0; wrap |= bit; }
        bit <<= 1;
        imp = mul(imp, dec);
        if (!(1.0f > ph)) ph = sub(ph, 1.0f);
    }
    moveShape();
    return wrap;
}

// RAMP (0x89508800).  SAW's breakpoints with d = p and no fold: each cycle
// rises 0…1 (over 0…a·p, a…b) and falls 1…−1 (over a·p…a, b…1).
uint32_t XtAnalogOsc::ramp(float* lr, uint32_t sync) {
    const float a = fatC, p = pwC, ap = mul(p, a), bb = sub(add(a, p), ap);
    const float k0 = div(1.0f, ap), kad = div(2.0f, sub(ap, a)), kba = div(1.0f, sub(bb, a)), kb1 = div(2.0f, sub(bb, 1.0f));
    const float inc = mul(ratio_, kPhaseInc);
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = 0.0f;
        float y;
        if (!(bb > ph)) { y = sub(mul(sub(ph, 1.0f), kb1), 1.0f); fl |= 2; }
        else if (!(a > ph)) { y = mul(sub(ph, a), kba); fl |= 2; }
        else if (!(ap > ph)) { y = sub(mul(sub(ph, a), kad), 1.0f); fl |= 1; }
        else { y = mul(ph, k0); fl |= 1; }
        y = mul(add(y, imp), gainC);
        if (fl == 3) { fl = 0; wrap |= bit; }
        ph = add(ph, inc);
        bit <<= 1;
        y = mul(y, kFull);
        lr[2 * i] = lr[2 * i + 1] = y;
        if (!(1.0f > ph)) ph = sub(ph, 1.0f);
        gainC = fmac(kStep, sub(gainT, gainC), gainC);
        imp = mul(imp, dec);
    }
    moveShape();
    return wrap;
}

// JUNO (0x89508db0): a rising saw each cycle (−1…1 over 0…a and a…1),
// held at −1 − Impact by a pulse at twice its rate: low over each half
// cycle's first (1 − p) part, so p is the share it is heard.
uint32_t XtAnalogOsc::juno(float* lr, uint32_t sync) {
    const float a = fatC, p = pwC;
    const float k1 = div(2.0f, add(a, -1.0f)), k0 = div(2.0f, a);
    const float h1 = mul(add(1.0f, a), kHalf), a2 = mul(a, kHalf);
    const float q0 = mul(a2, p), e6 = sub(a2, q0), e8 = sub(a, q0);
    const float q1 = mul(sub(h1, a), p), e9 = sub(h1, q1), e11 = sub(1.0f, q1);
    const float inc = mul(ratio_, kPhaseInc);
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = 0.0f;
        float y;
        if (a > ph) { y = mul(k0, ph); fl |= 1; }
        else { y = mul(k1, sub(a, ph)); fl |= 2; }
        y = add(add(y, -1.0f), imp);
        const bool high = ph > e11 || (!(ph > h1) && (ph > e9 || (!(ph > a) && (ph > e8 || (!(ph > a2) && ph > e6)))));
        if (!high) y = sub(-1.0f, imp);
        y = mul(mul(y, gainC), kFull);
        lr[2 * i] = lr[2 * i + 1] = y;
        gainC = fmac(kStep, sub(gainT, gainC), gainC);
        ph = add(ph, inc);
        if (fl == 3) { fl = 0; wrap |= bit; }
        if (!(1.0f > ph)) ph = add(ph, -1.0f);
        bit <<= 1;
        imp = mul(imp, dec);
    }
    moveShape();
    return wrap;
}

// HQ-SAW and HQ-SQUARE: a leaky integrator (+0x1e4) of a band-limited
// impulse, A (interpolated) × B (the window) × k3, fired as the scaled phase
// x crosses 0.  Lengths are in samples × 32768 (P the period; HQ-SQUARE's
// halves L1 = P(1 − p), L2 = P·p).  The impulse is as wide as Pc, the
// shorter half (the whole period for HQ-SAW) within 2…144 samples; x =
// phase·8192/Pc, so the window is |x| < 8192 and x steps by 8192·65536/Pc.
// The impulse's gain g = max(¼, ½ − 1.42845/(Pc/32768 − 1)).  The phase
// (+0x1d4) is kept as x·Pc/8192.
XtAnalogOsc::HqFrame XtAnalogOsc::hqFrame() const {
    HqFrame h;
    const float f = mul(ratio_, 440.0f), half = div(K(0x4e2c4400), f);        // 44100·16384/f
    h.p = mul(half, 2.0f);
    float m = h.p;
    if (code == 1) {
        const float d = mul(sub(1.0f, mul(pwC, 2.0f)), half);
        h.l1 = add(half, d);
        h.l2 = sub(half, d);
        m = d > 0.0f ? h.l2 : h.l1;
    }
    h.pc = m > K(0x4a8ffffc) ? K(0x4a8ffffc) : (65536.0f > m ? 65536.0f : m);
    float g = sub(kHalf, div(K(0x3fb6d75a), fmac(h.pc, K(0x37ffffff), -1.0f)));
    if (0.25f > g) g = 0.25f;
    h.k1 = div(8192.0f, h.pc);
    h.k2 = { div(mul(g, K(0x3affffff)), h.k1), hq_ };                          // 2^−9, a unit below
    h.k3 = mul(g, K(0x380f1a9f));
    h.leak = add(div(K(0xc6645a1d), h.p), 1.0f);                                // 1 − 14614.5/P
    return h;
}

namespace {
// The impulse's place for x (0x89506080): A at x·k2, interpolated, and B at x; in k2's tables, else rom.2's (v337)
struct HqTap {
    const float* a = nullptr;
    const float* b = nullptr;
    float frac = 0;
    void at(float x, const XtAnalogHqScale& k2) {
        if (!(8192.0f > x) || !(add(x, 8192.0f) > 0.0f)) { a = nullptr; return; }
        const float t = mul(k2.k, x);
        const int i = ftrc(t);
        a = (k2.t.a ? k2.t.a : T.hqA) + i;
        frac = sub(t, flt(i));
        b = (k2.t.b ? k2.t.b : T.hqB) + ftrc(x);
    }
    float value() const { return mul(fmac(sub(a[1], a[0]), frac, a[0]), *b); }
};
} // namespace

constexpr float kHqY = K(0x57000000), kHqImp = K(0x4f000000), kHqDc = K(0xce800000);   // 2^47, 2^31, −2^30

// HQ-SAW (0x895063f0): x runs over ±P·8192/Pc, an impulse up at each 0 and
// a DC step of −1.118/P every sample; out = (y·2^47 + Impact·2^31 − 2^30)·gain.
// No Fat or PW.
uint32_t XtAnalogOsc::hqSaw(float* lr, uint32_t sync) {
    const HqFrame h = hqFrame();
    const float dc = -div(K(0x3f8f1aa0), h.p);
    const float step = mul(h.k1, 65536.0f), top = mul(h.p, h.k1), back = mul(top, -2.0f);
    float x = mul(ph, h.k1);
    HqTap q;
    q.at(x, h.k2);
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) { hy = 0.0f; hs = 0; x = 0.0f; }   // the tap stays where it was
        hy = mul(hy, h.leak);
        if (q.a) hy = fmac(q.value(), h.k3, hy);
        hy = add(hy, dc);
        x = add(x, step);
        if (x > top) { wrap |= bit; x = add(x, back); }
        q.at(x, h.k2);
        const float y = mul(add(fmac(hy, kHqY, mul(imp, kHqImp)), kHqDc), gainC);
        imp = mul(imp, dec);
        lr[2 * i] = lr[2 * i + 1] = y;
        gainC = fmac(sub(gainT, gainC), kStep, gainC);
        bit <<= 1;
    }
    ph = div(x, h.k1);
    return wrap;
}

// HQ-SQUARE (0x895060e0): x rises to L1 and falls to −L2 (×8192/Pc),
// reflected at each (+0x1e8 the direction), an impulse up as it crosses 0
// rising and down falling: high for the (1 − p) share.  The wrap bit at
// each turn at L1.  PW moves 0.2 of the way once a block; Fat not.
uint32_t XtAnalogOsc::hqSquare(float* lr, uint32_t sync) {
    const HqFrame h = hqFrame();
    const float step = mul(h.k1, 65536.0f), a1 = mul(h.l1, h.k1), a2 = mul(h.l2, h.k1);
    const float a1x2 = mul(a1, 2.0f), a2x2 = mul(a2, -2.0f);
    float x = mul(ph, h.k1);
    HqTap q;
    q.at(x, h.k2);
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) { x = 0.0f; hy = 0.0f; hs = 0; }
        hy = mul(hy, h.leak);
        if (hs == 0) {
            if (q.a) hy = fmac(q.value(), h.k3, hy);
            x = add(x, step);
            if (x > a1) { x = sub(a1x2, x); hs = 1; wrap |= bit; }
        } else {
            if (q.a) hy = sub(hy, mul(q.value(), h.k3));
            x = add(x, -step);
            if (-a2 > x) { x = sub(a2x2, x); hs = 0; }
        }
        q.at(x, h.k2);
        const float y = mul(add(fmac(hy, kHqY, mul(imp, kHqImp)), kHqDc), gainC);
        lr[2 * i] = lr[2 * i + 1] = y;
        imp = mul(imp, dec);
        gainC = fmac(sub(gainT, gainC), kStep, gainC);
        bit <<= 1;
    }
    pwC = fmac(sub(pwT, pwC), K(0x3e4ccccd), pwC);
    ph = div(x, h.k1);
    return wrap;
}

// LA-SQUARE and LA-SAW share a frame.  A phase of 0…1 (+0x1d4) holds two
// cycles, the first over 0…a; x = 0…1 within its cycle.  The wave is a
// trapezium, g = (w − |2x − 1|)·q within ±1, shaped by g·(2 − |g|): w the
// Pulse Width (+0x1cc) and q the steepness (+0x228), the corner's ratio to the
// wave.  The gain and these move every sample.  The flags are 2 in the first
// cycle and 1 in the second.  out = (y + Impact)·gain.
inline float laOut(float g) { return mul(g, sub(2.0f, std::fabs(g))); }

// LA-SAW (0x895081f0): the trapezium × a second wave z (+0x218, 4·inc a sample
// down over ±1, shaped alike), which gives the saw's slope.  It moves by four
// subtractions.  A sync bit also sets z to ½.
uint32_t XtAnalogOsc::laSaw(float* lr, uint32_t sync) {
    const float inc = laInc;
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) { ph = 0.0f; ph2 = kHalf; }
        float x;
        if (fatC > ph) { x = div(ph, fatC); fl |= 2; }
        else { x = div(sub(ph, fatC), sub(1.0f, fatC)); fl |= 1; }
        ph = add(ph, inc);
        if (fl == 3) { wrap |= bit; fl = 0; }
        float g = mul(sub(pwC, std::fabs(sub(add(x, x), 1.0f))), qC);
        if (g > 1.0f) g = 1.0f;
        else if (-1.0f > g) g = -1.0f;
        g = laOut(g);
        if (!(1.0f > ph)) ph = sub(ph, 1.0f);
        const float w = sub(mul(std::fabs(ph2), 2.0f), 1.0f);
        g = mul(g, laOut(w));
        ph2 = sub(sub(sub(sub(ph2, inc), inc), inc), inc);
        if (!(ph2 > -1.0f)) ph2 = add(ph2, 2.0f);
        fatC = add(mul(fatC, kLaMove), fatT);
        pwC = add(mul(pwC, kLaMove), pwT);
        qC = add(mul(qC, kLaMove), qT);
        const float y = mul(add(g, imp), gainC);
        lr[2 * i] = lr[2 * i + 1] = y;
        imp = mul(imp, dec);
        gainC = add(mul(gainC, K(0x3f780000)), gainT);
        bit <<= 1;
    }
    return wrap;
}

// LA-SQUARE (0x89508540): the trapezium alone.  At the turn it compares the
// other way (ph > a), and a sync bit takes the second cycle's branch, so x
// starts at −a/(1 − a).
uint32_t XtAnalogOsc::laSquare(float* lr, uint32_t sync) {
    const float inc = laInc;
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        const bool second = sync & bit ? true : ph > fatC;
        if (sync & bit) ph = 0.0f;
        float x;
        if (second) { x = div(sub(ph, fatC), sub(1.0f, fatC)); fl |= 1; }
        else { x = div(ph, fatC); fl |= 2; }
        ph = add(ph, inc);
        if (fl == 3) { wrap |= bit; fl = 0; }
        float g = mul(sub(pwC, std::fabs(sub(add(x, x), 1.0f))), qC);
        if (g > 1.0f) g = 1.0f;
        else if (-1.0f > g) g = -1.0f;
        g = laOut(g);
        if (!(1.0f > ph)) ph = sub(ph, 1.0f);
        fatC = add(mul(fatC, kLaMove), fatT);
        pwC = add(mul(pwC, kLaMove), pwT);
        qC = add(mul(qC, kLaMove), qT);
        const float y = mul(add(g, imp), gainC);
        lr[2 * i] = lr[2 * i + 1] = y;
        imp = mul(imp, dec);
        gainC = add(mul(gainC, K(0x3f780000)), gainT);
        bit <<= 1;
    }
    return wrap;
}

// SUPER-SAW (0x89507520): seven saws, each its own phase of 0…1 a cycle, at
// ratio·440/44100 and ± the spread × that × 1, 3.2 and 5.6.  Each rises −1…+1
// over 0…s (+0x1c8, ratio·Slope·0.01) and falls back over s…1.  out =
// ((centre·0.2 + sum·m)·4(1 − 2.2·m) + Impact)·gain·2^31, m the side saws'
// level.  The mask follows the centre.  A sync bit sets the phases 0, 0.1 …
// 0.6.  Once a block the spread and m move 0.2 of the way.
uint32_t XtAnalogOsc::superSaw(float* lr, uint32_t sync) {
    const float s = pwT, s1 = sub(1.0f, s);
    const float step = mul(ratio_, K(0x3c2377ed)), d = mul(ssDetC, step), d3 = mul(d, K(0x404ccccd)), d5 = mul(d, K(0x40b33333));
    const float inc[6] = { add(step, d), sub(step, d), add(step, d3), sub(step, d3), add(step, d5), sub(step, d5) };
    const float m = ssMixC, k = mul(sub(1.0f, mul(m, K(0x400ccccd))), 4.0f);
    auto wave = [&](float p) { return fmac(s > p ? div(p, s) : div(sub(1.0f, p), s1), 2.0f, -1.0f); };
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) {
            static constexpr float start[6] = { K(0x3dcccccd), K(0x3e4ccccd), K(0x3e999999), K(0x3ecccccd), K(0x3f000000), K(0x3f199999) };
            ph = 0.0f;
            std::copy(start, start + 6, ss);
        }
        const float y0 = wave(ph);
        ph = add(ph, step);
        if (!(1.0f > ph)) { ph = add(ph, -1.0f); wrap |= bit; }
        float y[6];
        for (int j = 0; j < 6; ++j) {
            y[j] = wave(ss[j]);
            ss[j] = add(ss[j], inc[j]);
            if (!(1.0f > ss[j])) ss[j] = add(ss[j], -1.0f);
        }
        const float sum = add(add(add(add(add(y[0], y[1]), y[2]), y[3]), y[4]), y[5]);
        const float x = fmac(fmac(sum, m, mul(y0, K(0x3e4ccccd))), k, imp);
        lr[2 * i] = lr[2 * i + 1] = mul(mul(x, gainC), kFull31);
        imp = mul(imp, dec);
        gainC = fmac(sub(gainT, gainC), kStep, gainC);
        bit <<= 1;
    }
    ssDetC = fmac(sub(ssDetT, ssDetC), K(0x3e4ccccd), ssDetC);
    ssMixC = fmac(sub(ssMixT, ssMixC), K(0x3e4ccccd), ssMixC);
    return wrap;
}

// A tap of the delay line (0x89504950), t samples back from w
static float lineTap(const int8_t* line, int w, float t) {
    const int n = ftrc(t);
    const float f = sub(t, flt(n));
    int i0 = w - n, i1 = i0 - 1;
    if (i0 < 0) i0 += XtAnalogShared::kLineLen;
    if (i1 < 0) i1 += XtAnalogShared::kLineLen;
    return div(fmac(flt(line[i0]), sub(1.0f, f), mul(flt(line[i1]), f)), 127.0f);
}

// FEEDBACK-OSC (0x89507900): a saw (the phase of 0…1 a cycle at ratio·440/44100;
// rising over 0…s, falling over s…1) into a delay line of signed bytes, 8 bits
// at 44.1 kHz.  Two taps feed back: one period back (t = 1/step, halved until
// it is at most 2699) at 0.32, and t·(½ + +0x250) back at 1.6·+0x258.  The sum
// within ±1, z = x·0.99804 + state, state moving by z·(−0.003919) (+0x274, a
// DC block); z·0.66·127 goes into the line, and out = (z + Impact)·gain·2^31.
// The mask follows the phase.  A sync bit only resets the phase.  Once a block
// +0x250 and +0x258 move 0.2 of the way.
uint32_t XtAnalogOsc::feedbackOsc(float* lr, uint32_t sync) {
    const float s = pwT, s1 = sub(1.0f, s);
    const float step = mul(ratio_, K(0x3c2377ed));
    float t = div(1.0f, step);
    while (t > 2699.0f) t = div(t, 2.0f);
    const float t2 = mul(t, add(ssDetC, kHalf)), lev = mul(ssMixC, K(0x3fcccccd));
    int8_t* line = shared_->line[fbSlot];
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = 0.0f;
        const float v = s > ph ? div(ph, s) : div(sub(1.0f, ph), s1);
        ph = add(ph, step);
        if (!(1.0f > ph)) { ph = add(ph, -1.0f); wrap |= bit; }
        float x = mul(fmac(v, 2.0f, -1.0f), K(0x3f0ccccc));
        x = fmac(lineTap(line, fbW, t), K(0x3ea3d709), x);
        x = fmac(lineTap(line, fbW, t2), lev, x);
        if (x > 1.0f) x = 1.0f;
        else if (-1.0f > x) x = -1.0f;
        const float z = fmac(x, K(0x3f7f7f8d), fbZ);
        fbZ = fmac(z, K(0xbb806af3), fbZ);
        if (++fbW >= XtAnalogShared::kLineLen) fbW = 0;
        line[fbW] = (int8_t)ftrc(mul(mul(z, K(0x3f28f5c2)), 127.0f));
        lr[2 * i] = lr[2 * i + 1] = mul(mul(add(z, imp), gainC), kFull31);
        imp = mul(imp, dec);
        gainC = fmac(sub(gainT, gainC), kStep, gainC);
        bit <<= 1;
    }
    ssDetC = fmac(sub(ssDetT, ssDetC), K(0x3e4ccccd), ssDetC);
    ssMixC = fmac(sub(ssMixT, ssMixC), K(0x3e4ccccd), ssMixC);
    return wrap;
}

// NOISE (0x89504a40): integer random values (two states: +0x1dc, cleared at
// note-on, and +0x244), each held for the hold's samples, the hold starting
// again every block; (Impact + value)·gain, the value already ±2^31.  No
// phase, sync, Fat or PW; returns 0.
// X-MOD (0x89507b60): SAW's wave with the phase moved by the other OSC's output,
// (L/2^31 + R/2^31)/2 × 0.2·depth per sample, and that buffer cleared.  A wrap
// sets a mask bit only if a·d == a, which never happens: the firmware keeps three
// copies of its loop for that, and the port one test.  The phase comes back up by
// 1 when the modulation takes it to 0 or below, and may stay out of range.  Out =
// (y·sign + Impact)·gain·2^31.  Each block Fat, PW and depth move 0.2 of the way.
uint32_t XtAnalogOsc::xMod(float* lr, uint32_t sync, float* mod) {
    const float inc = mul(ratio_, K(0x3ba377ed));
    float d = sub(kHalf, pwC), sign = 1.0f;
    if (0.0f > d) { sign = -1.0f; d = add(d, 1.0f); }
    const float a = fatC, ad = mul(a, d), bb = fmac(sub(1.0f, a), d, a);
    const float k0 = div(2.0f, ad), kad = div(2.0f, sub(ad, a)), kba = div(2.0f, sub(bb, a)), kb1 = div(2.0f, add(bb, -1.0f));
    const float depth = mul(ssDetC, K(0x3e4ccccd));
    const bool wrapsMask = ad == a;
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = 0.0f;
        float y;
        if (!(bb > ph)) { y = fmac(add(ph, -1.0f), kb1, -1.0f); fl |= 2; }
        else if (!(a > ph)) { y = fmac(add(ph, -a), kba, -1.0f); fl |= 2; }
        else {
            fl |= 1;
            y = ad > ph ? fmac(ph, k0, -1.0f) : fmac(add(ph, -a), kad, -1.0f);
        }
        if (fl == 3) { fl = 0; wrap |= bit; }
        float m = 0.0f;
        if (mod) {
            m = div(add(div(mod[2 * i], kFull31), div(mod[2 * i + 1], kFull31)), 2.0f);
            mod[2 * i] = mod[2 * i + 1] = 0.0f;
        }
        ph = add(fmac(m, depth, ph), inc);
        if (!(1.0f > ph)) {
            ph = add(ph, -1.0f);
            if (wrapsMask) wrap |= bit;
        } else if (!(ph > 0.0f)) ph = add(ph, 1.0f);
        const float out = mul(mul(fmac(y, sign, imp), gainC), kFull31);
        lr[2 * i] = lr[2 * i + 1] = out;
        imp = mul(imp, dec);
        gainC = fmac(sub(gainT, gainC), kStep, gainC);
        bit <<= 1;
    }
    constexpr float kMove = K(0x3e4ccccd);
    fatC = fmac(sub(fatT, fatC), kMove, fatC);
    pwC = fmac(sub(pwT, pwC), kMove, pwC);
    ssDetC = fmac(sub(ssDetT, ssDetC), kMove, ssDetC);
    return wrap;
}

uint32_t XtAnalogOsc::noise(float* lr) {
    const int n0 = hold > 0 ? hold : 1;        // the firmware never ends a block with a hold of 0; it never gets one
    int left = 32;
    while (left > 0) {
        fl = fl * 0xffffff06u + s2 * 127u + 30u;     // −250·s1 + 127·s2 + 30
        s2 = s2 * 252u + fl;
        const float v = flt((int32_t)fl);
        for (int n = n0; n > 0 && left > 0; --n, --left) {
            const float y = mul(add(imp, v), gainC);
            imp = mul(imp, dec);
            lr[0] = lr[1] = y;
            lr += 2;
            gainC = fmac(sub(gainT, gainC), kStep, gainC);
        }
    }
    return 0;
}

// The sub oscillator's routines.  Two waves, each with a phase of 0…1 a cycle
// (+0x1d4 at step +0x1f4, the mask following it; +0x1fc at step +0x1f8) and a
// Pulse Width (+0x1cc, +0x1f0); out = (y + second·level + Impact)·gain.  Pulse
// Widths, steepness and the level move x·0.998 + target every sample, the gain
// x·0.96875 + target.
static inline float clip1(float g) { return g > 1.0f ? 1.0f : (-1.0f > g ? -1.0f : g); }
static inline float subWave(float p, float w) {   // rising to +1 at w, falling back
    const float v = w > p ? div(p, w) : div(sub(1.0f, p), sub(1.0f, w));
    return sub(add(v, v), 1.0f);
}
static inline float trapezium(float p, float w, float q) { return clip1(mul(sub(w, std::fabs(sub(add(p, p), 1.0f))), q)); }

// SAW (0x89508f30), TRIANGLE (0x89509680) and SINE (0x89509230).  A sync bit sets
// the phases to the Pulse Widths (SAW) or half of them.  SINE shapes each y·(2 − |y|),
// the second wave after its level.
uint32_t XtAnalogOsc::subPeak(float* lr, uint32_t sync, bool halfSync, bool shaped) {
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) {
            ph = halfSync ? mul(pwC, kHalf) : pwC;
            sph = halfSync ? mul(swC, kHalf) : swC;
        }
        float y = subWave(ph, pwC);
        pwC = add(mul(pwC, kLaMove), pwT);
        ph = add(ph, laInc);
        if (!(1.0f > ph)) { wrap |= bit; ph = sub(ph, 1.0f); }
        if (shaped) y = mul(y, sub(2.0f, std::fabs(y)));
        float u = subWave(sph, swC);
        swC = add(mul(swC, kLaMove), swT);
        sph = add(sph, subInc);
        if (!(1.0f > sph)) sph = sub(sph, 1.0f);
        u = mul(u, lvlC);
        if (shaped) u = mul(u, sub(2.0f, std::fabs(u)));
        y = add(y, u);
        lvlC = add(mul(lvlC, kLaMove), lvlT);
        lr[2 * i] = lr[2 * i + 1] = mul(add(y, imp), gainC);
        imp = mul(imp, dec);
        gainC = add(mul(gainC, K(0x3f780000)), gainT);
        bit <<= 1;
    }
    return wrap;
}

// SQUARE (0x89509360): trapezia, (w − |2p − 1|)·q within ±1.  A sync bit sets the
// phases to (1 − w)/2.  out = −(y − Impact)·gain.
uint32_t XtAnalogOsc::subSquare(float* lr, uint32_t sync) {
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) {
            ph = mul(sub(1.0f, pwC), kHalf);
            sph = mul(sub(1.0f, swC), kHalf);
        }
        const float g = trapezium(ph, pwC, sqC);
        ph = add(ph, laInc);
        if (!(1.0f > ph)) { wrap |= bit; ph = sub(ph, 1.0f); }
        const float u = mul(trapezium(sph, swC, sq2C), lvlC);
        sph = add(sph, subInc);
        if (!(1.0f > sph)) sph = sub(sph, 1.0f);
        pwC = add(mul(pwC, kLaMove), pwT);
        lr[2 * i] = lr[2 * i + 1] = -mul(sub(add(g, u), imp), gainC);
        imp = mul(imp, dec);
        gainC = add(mul(gainC, K(0x3f780000)), gainT);
        sqC = add(mul(sqC, kLaMove), sqT);
        swC = add(mul(swC, kLaMove), swT);
        lvlC = add(mul(lvlC, kLaMove), lvlT);
        sq2C = add(mul(sq2C, kLaMove), sq2T);
        bit <<= 1;
    }
    return wrap;
}

// RAMP (0x89508960): 0…1 over 0…w, 1…−1 over w…1 − k, −1…0 over the last k (+0x208,
// +0x210).  A sync bit sets the phases to 0.
static inline float subRampWave(float p, float w, float k) {
    if (w > p) return div(p, w);
    const float e = sub(1.0f, k);
    if (e > p) { const float y = div(sub(w, p), sub(e, w)); return add(add(y, y), 1.0f); }
    return div(sub(p, 1.0f), k);
}
uint32_t XtAnalogOsc::subRamp(float* lr, uint32_t sync) {
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = sph = 0.0f;
        const float y = subRampWave(ph, pwC, rampK);
        ph = add(ph, laInc);
        pwC = add(mul(pwC, kLaMove), pwT);
        if (!(1.0f > ph)) { wrap |= bit; ph = sub(ph, 1.0f); }
        const float u = mul(subRampWave(sph, swC, rampK2), lvlC);
        sph = add(sph, subInc);
        if (!(1.0f > sph)) sph = sub(sph, 1.0f);
        lr[2 * i] = lr[2 * i + 1] = mul(add(add(y, u), imp), gainC);
        imp = mul(imp, dec);
        gainC = add(mul(gainC, K(0x3f780000)), gainT);
        lvlC = add(mul(lvlC, kLaMove), lvlT);
        swC = add(mul(swC, kLaMove), swT);
        bit <<= 1;
    }
    return wrap;
}

// JUNO (0x89508060): a rising saw 2p − 1 cut off by a pulse at twice its rate,
// (|2x − 1| − 1 + w)·q, x = 2(p + w/4) wrapped to 0…1; the lower of the two, at
// least −1.  A sync bit sets the phases to 0.
static inline float subJunoWave(float p, float w, float q) {
    float x = add(mul(0.25f, w), p);
    x = add(x, x);
    if (!(1.0f > x)) x = sub(x, 1.0f);
    else if (0.0f > x) x = add(x, 1.0f);
    x = mul(add(sub(std::fabs(sub(add(x, x), 1.0f)), 1.0f), w), q);
    const float s = sub(add(p, p), 1.0f);
    return x > s ? s : (-1.0f > x ? -1.0f : x);
}
uint32_t XtAnalogOsc::subJuno(float* lr, uint32_t sync) {
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = sph = 0.0f;
        const float y = subJunoWave(ph, pwC, sqC);
        ph = add(ph, laInc);
        if (!(1.0f > ph)) { wrap |= bit; ph = sub(ph, 1.0f); }
        const float u = mul(subJunoWave(sph, swC, sq2C), lvlC);
        sph = add(sph, subInc);
        if (!(1.0f > sph)) sph = sub(sph, 1.0f);
        pwC = add(mul(pwC, kLaMove), pwT);
        lr[2 * i] = lr[2 * i + 1] = mul(add(add(y, u), imp), gainC);
        imp = mul(imp, dec);
        gainC = add(mul(gainC, K(0x3f780000)), gainT);
        swC = add(mul(swC, kLaMove), swT);
        sqC = add(mul(sqC, kLaMove), sqT);
        lvlC = add(mul(lvlC, kLaMove), lvlT);
        sq2C = add(mul(sq2C, kLaMove), sq2T);
        bit <<= 1;
    }
    return wrap;
}

// LA-SQUARE (0x89508670): trapezia shaped g·(2 − |g|), the steepness +0x228 and
// +0x230.  A sync bit sets the phases to 0.  out = (−y + Impact)·gain.
uint32_t XtAnalogOsc::subLaSquare(float* lr, uint32_t sync) {
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) ph = sph = 0.0f;
        const float g = laOut(trapezium(ph, pwC, qC));
        ph = add(ph, laInc);
        if (!(1.0f > ph)) { wrap |= bit; ph = sub(ph, 1.0f); }
        const float u = mul(laOut(trapezium(sph, swC, q2C)), lvlC);
        sph = add(sph, subInc);
        if (!(1.0f > sph)) sph = sub(sph, 1.0f);
        const float y = add(g, u);
        qC = add(mul(qC, kLaMove), qT);
        q2C = add(mul(q2C, kLaMove), q2T);
        lvlC = add(mul(lvlC, kLaMove), lvlT);
        pwC = add(mul(pwC, kLaMove), pwT);
        swC = add(mul(swC, kLaMove), swT);
        lr[2 * i] = lr[2 * i + 1] = mul(add(-y, imp), gainC);
        imp = mul(imp, dec);
        gainC = add(mul(gainC, K(0x3f780000)), gainT);
        bit <<= 1;
    }
    return wrap;
}

// LA-SAW (0x89508350): LA-SQUARE's waves, each × a second one (+0x218, +0x21c;
// each step twice a sample, down over ±1, shaped alike).  A sync bit sets the
// phases to 0 and these to ½.
uint32_t XtAnalogOsc::subLaSaw(float* lr, uint32_t sync) {
    auto second = [](float& z, float s) {
        z = sub(sub(z, s), s);
        if (!(z > -1.0f)) z = add(z, 2.0f);
        const float a = std::fabs(z);
        return laOut(sub(add(a, a), 1.0f));
    };
    uint32_t bit = 1, wrap = 0;
    for (int i = 0; i < 32; ++i) {
        if (sync & bit) { ph = sph = 0.0f; ph2 = ph3 = kHalf; }
        float g = laOut(trapezium(ph, pwC, qC));
        g = mul(g, second(ph2, laInc));
        ph = add(ph, laInc);
        if (!(1.0f > ph)) { wrap |= bit; ph = sub(ph, 1.0f); }
        float u = mul(laOut(trapezium(sph, swC, q2C)), lvlC);
        u = mul(u, second(ph3, subInc));
        sph = add(sph, subInc);
        if (!(1.0f > sph)) sph = sub(sph, 1.0f);
        const float y = add(g, u);
        lr[2 * i] = lr[2 * i + 1] = mul(add(-y, imp), gainC);
        imp = mul(imp, dec);
        gainC = add(mul(gainC, K(0x3f780000)), gainT);
        lvlC = add(mul(lvlC, kLaMove), lvlT);
        pwC = add(mul(pwC, kLaMove), pwT);
        swC = add(mul(swC, kLaMove), swT);
        qC = add(mul(qC, kLaMove), qT);
        q2C = add(mul(q2C, kLaMove), q2T);
        bit <<= 1;
    }
    return wrap;
}

// The calibration's system parameters for xt_analog's check (XtAnalogSys.h): one read, 0 for another ID, and one set
int xtAnalogSys(int id) {
    return id >= kSys0 && id < kSys0 + kSysN ? T.sys[id - kSys0] : 0;
}
void xtAnalogSetSys(int id, int value) {
    if (id >= kSys0 && id < kSys0 + kSysN) T.sys[id - kSys0] = value;
}
// The check of all this against the firmware, xt_analog, is XtAnalogCheck.h and its files (XT_ANALOG_MAIN; from v676).
