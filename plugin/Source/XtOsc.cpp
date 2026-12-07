// The XT's VariPhrase OSC converter — see XtOsc.h.  Single precision as the
// SH-4 computes it (XtFloat.h).
#include "XtOsc.h"
#include "XtEnvelope.h"
#include "XtFloat.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

constexpr uint32_t kRomBase = 0x89300000;
constexpr uint32_t kLevelTab = 0x897cfcb8;   // u16 ×128: 32768·(k/127)², truncated (Energy, OSC levels)
constexpr uint32_t kPanTab = 0x897cfdb8;     // u16 ×128: the patch TVA's pan law, 1 at 63 and 64 (0x894ea380)
// exp2 (0x894ec090): 2^(hi/256) and 2^(lo/65536) for the bytes of a 16-bit
// fraction, 2^n for the integer part; then the same for negative arguments.
constexpr uint32_t kExpHi = 0x897d0228, kExpLo = 0x897d0628, kExpInt = 0x897d1228;
constexpr uint32_t kExpHiNeg = 0x897d0a28, kExpLoNeg = 0x897d0e28, kExpIntNeg = 0x897d1244;
// velocity (0x894ebd60): the sens table (u16 ×200, 65536·s/200) and the
// pointers to the seven 128-byte velocity curves
constexpr uint32_t kVelSens = 0x897cfeda, kVelCurves = 0x897cfb9c;
constexpr uint32_t kExpPTab = 0x897eeebc, kExpQTab = 0x897eeed8;
constexpr uint32_t kMxValue = 0x897cf11e, kMxLimit = 0x897cf080;   // u16 ×128: 8192·x/127, as stored; u16 per slot
// the Time Trip pad: its angle by x, y from the centre (0x894f42b0), and the steps to a turn and
// the offset into a step (0x894f41d0, 0x894d8740's index 2)
constexpr uint32_t kPadAngle = 0x897d1c8c, kPadSteps = 0x897d3d8e, kPadOffset = 0x897d3da0;

struct Tables {
    uint16_t level[128], pan[128];
    float hi[256], lo[256], in[7], hiN[256], loN[256], inN[7];
    float keyScale[41][128];                  // xtOscSetTimeKeyScales
    uint16_t velSens[200];
    uint8_t velCurve[7][128];
    float waveGain[25];                       // xtOscSetWaveGains, −12…+12 dB
    float outGain[97];                        // xtOscSetOutGains, −48…+48 dB
    float pitchRatio[127];                    // xtOscSetPitchRatios, Pitch −63…+63
    float expP[7], expQ[7];                   // expf's polynomials (0x89531a28)
    uint16_t mxValue[128], mxLimit[kXtMatrixSlots];   // the Matrix: a controller's value, a slot's limit
    uint8_t mxSlot[kXtMatrixSlots];           // xtOscSetMatrixTables
    int16_t mxSens[kXtMatrixSlots * 127];
    uint8_t padAngle[65][65][2];
    uint16_t padSteps[3], padOffset[3];
    bool keyScales = false, waveGains = false, outGains = false, pitchRatios = false, mxReady = false, ok = false;
} T;

template <class V> bool readAt(FILE* f, uint32_t addr, V* v, size_t n) {
    return std::fseek(f, (long)(addr - kRomBase), SEEK_SET) == 0 && std::fread(v, sizeof(V), n, f) == n;
}

// 2^(kf·(key − 60)/1200): the exponent as 0x894e0da0 forms it, then powf
float timeKeyScale(int kf, int key) {
    if (kf == 0) return 1.0f;
    if (T.keyScales && kf >= -200 && kf <= 200 && kf % 10 == 0 && key >= 0 && key < 128)
        return T.keyScale[(kf + 200) / 10][key];
    const float e = xtf::div(xtf::flt((int16_t)kf * (int16_t)(key - 60)), 1200.0f);
    return (float)std::pow(2.0, (double)e);
}

// The depth curve the time envelope and LFO depths share: d/20 within ±60,
// then on to ±5 at ±63 (2d − 120 is formed with FMAC).
float timeDepth(int d) {
    using namespace xtf;
    const float x = flt(d);
    if (x > 60.0f) return add(3.0f, div(add(mul(x, 2.0f), -120.0f), 3.0f));
    if (-60.0f > x) return add(-3.0f, div(add(mul(x, -2.0f), -120.0f), -3.0f));
    return add(div(x, 20.0f), 0.0f);
}

int clamp63(int d) { return d > 63 ? 63 : d < -63 ? -63 : d; }

// A level with its key follow (0x894e0c90, and the patch TVA's Level and Pan): the
// value + trunc(127·kf·(key − 60)/6000), by a reciprocal multiply, within 0…127.
int keyTerm(int kf, int key) {
    const int32_t p = 127 * (int32_t)(int16_t)kf * (int32_t)(int16_t)(key - 60);
    int32_t q = (int32_t)(((int64_t)p * 0x057619f1) >> 32) >> 7;
    q += (int32_t)((uint32_t)q >> 31);
    return q;
}

int levelAtKey(int level, int kf, int key) {
    int x = level > 127 ? 127 : level < 0 ? 0 : level;
    x = (int16_t)(x + keyTerm(kf, key));
    return x > 127 ? 127 : x < 0 ? 0 : x;
}

// The patch TVA's Pan (0x894ea5a0) the same, but the knob and the Matrix's sum are not limited first
int panAtKey(int pan, int kf, int key) {
    const int x = (int16_t)((int16_t)pan + keyTerm(kf, key));
    return x > 127 ? 127 : x < 0 ? 0 : x;
}

} // namespace

bool xtOscLoadTables(const char* romPath) {
    T.ok = false;
    FILE* f = romPath ? std::fopen(romPath, "rb") : nullptr;
    if (!f) return false;
    uint32_t curvePtr[7];
    bool ok = readAt(f, kLevelTab, T.level, 128) && readAt(f, kPanTab, T.pan, 128)
           && readAt(f, kExpHi, T.hi, 256) && readAt(f, kExpLo, T.lo, 256) && readAt(f, kExpInt, T.in, 7)
           && readAt(f, kExpHiNeg, T.hiN, 256) && readAt(f, kExpLoNeg, T.loN, 256) && readAt(f, kExpIntNeg, T.inN, 7)
           && readAt(f, kVelSens, T.velSens, 200) && readAt(f, kVelCurves, curvePtr, 7)
           && readAt(f, kExpPTab, T.expP, 7) && readAt(f, kExpQTab, T.expQ, 7)
           && readAt(f, kMxValue, T.mxValue, 128) && readAt(f, kMxLimit, T.mxLimit, kXtMatrixSlots)
           && readAt(f, kPadAngle, &T.padAngle[0][0][0], 65 * 65 * 2) && readAt(f, kPadSteps, T.padSteps, 3) && readAt(f, kPadOffset, T.padOffset, 3);
    for (int c = 0; ok && c < 7; ++c)
        ok = curvePtr[c] >= kRomBase && curvePtr[c] < 0x89900000u && readAt(f, curvePtr[c], T.velCurve[c], 128);
    std::fclose(f);
    if (!ok) return false;
    // the sens table rises from 0; each curve runs from about 255 down to 0
    if (T.velSens[0] != 0 || !(T.velSens[199] > T.velSens[100]) || T.velSens[100] != 32768) return false;
    for (int c = 0; c < 7; ++c)
        if (T.velCurve[c][127] != 0 || T.velCurve[c][0] < 200) return false;
    // Sanity: the level curve runs 0…32768 and rises; the exp2 tables start
    // at 1 and the integer ones double and halve.
    if (T.level[0] != 0 || T.level[127] != 32768) return false;
    for (int i = 1; i < 128; ++i)
        if (!(T.level[i] > T.level[i - 1])) return false;
    // The pan law: silent at one end, unity at the centre, and never falling
    if (T.pan[0] != 0 || T.pan[63] != 32768 || T.pan[64] != 32768) return false;
    for (int i = 1; i < 128; ++i)
        if (T.pan[i] < T.pan[i - 1]) return false;
    if (T.hi[0] != 1.0f || T.lo[0] != 1.0f || T.hiN[0] != 1.0f || T.loN[0] != 1.0f) return false;
    if (T.padSteps[2] == 0 || T.padSteps[2] > 512 || T.padOffset[2] > 64) return false;
    for (int i = 0; i < 7; ++i)
        if (T.in[i] != std::ldexp(1.0f, i) || T.inN[i] != std::ldexp(1.0f, -i)) return false;
    T.ok = true;
    return true;
}

bool xtOscTablesLoaded() { return T.ok; }

void xtOscSetTimeKeyScales(const float* t) {
    for (int i = 0; i < 41; ++i)
        for (int k = 0; k < 128; ++k) T.keyScale[i][k] = t[i * 128 + k];
    T.keyScales = true;
}

float xtOscTimeKeyScale(int kf, int key) { return timeKeyScale(kf, key); }

float xtOscEnergy(int k) {
    if (!T.ok || k <= 0) return 0.0f;
    return xtf::div((float)T.level[k > 127 ? 127 : k], 32768.0f);
}

float xtOscTime(int t, int offset, int kf, int key, int ctrl, int beam) {
    using namespace xtf;
    // Time Offset (+0x61, 0x894e31d6): BWD −1, ZERO 0, FWD and above +1
    const float base = offset == 0 ? -1.0f : offset == 1 ? 0.0f : 1.0f;
    const float s = timeKeyScale(kf, key);
    float x = add(div(mul(flt((int16_t)ctrl), 63.0f), 12000.0f), flt((int16_t)t)), y;
    bool up = false, down = false;
    if (x > 63.0f) { x = 63.0f; up = true; }
    else if (-63.0f > x) { x = -63.0f; down = true; }
    else if (x > 60.0f) up = true;
    else if (-60.0f > x) down = true;
    if (up) {
        const float u = add(base, 3.0f);
        y = add(div(mul(sub(5.0f, u), add(x, -60.0f)), 3.0f), u);
    } else if (down) {
        const float u = add(base, -3.0f);
        y = add(div(mul(sub(-5.0f, u), add(x, 60.0f)), -3.0f), u);
    } else {
        y = add(div(x, 20.0f), base);
    }
    y = mul(add(div(flt(beam), 127.0f), y), s);
    return y > 5.0f ? 5.0f : (-5.0f > y ? -5.0f : y);
}

float xtOscTimeEnvDepth(int d) { return timeDepth((int16_t)d); }          // × the velocity factor (sens 0: 1)
float xtOscTimeLfoDepth(int d) { return timeDepth(clamp63((int16_t)d)); }

float xtOscFormant(int f, int kf, int key, int ctrl) {
    using namespace xtf;
    const float k = div(flt((int16_t)(key - 60) * (int16_t)kf), 1200.0f);
    // f·12000/63 + the controller, within ±12000, back to /63
    float v = add(div(mul(flt((int16_t)f), 12000.0f), 63.0f), flt((int16_t)ctrl));
    if (v > 12000.0f) v = 12000.0f;
    else if (-12000.0f > v) v = -12000.0f;
    const float r = add(div(mul(div(v, 12000.0f), 63.0f), 63.0f), k);
    return r > 1.0f ? 1.0f : (-1.0f > r ? -1.0f : r);
}

float xtOscFormantEnvDepth(int d) { return xtf::div(xtf::flt((int16_t)d), 63.0f); }   // × the velocity factor (1)
float xtOscFormantLfoDepth(int d) { return xtf::div(xtf::flt(clamp63((int16_t)d)), 63.0f); }

float xtOscExp2(float x) {
    using namespace xtf;
    const bool neg = 0.0f > x;
    if (neg) x = -x;
    int n = ftrc(x);
    const int q = ftrc(mul(sub(x, flt(n)), 65536.0f));    // the fraction, 16 bits
    if (n > 6) n = 6;                                      // the integer tables end at 2^±6
    const float* hi = neg ? T.hiN : T.hi;
    const float* lo = neg ? T.loN : T.lo;
    const float* in = neg ? T.inN : T.in;
    return mul(mul(hi[(q >> 8) & 0xff], in[n]), lo[q & 0xff]);
}

float xtOscWalk(float time, float env, float envDepth, float lfo, float lfoDepth, float waveFactor) {
    using namespace xtf;
    // (time + (env·depth + lfo·depth)) × the Time Trip factor (0x894f4c00: 1
    // without Time Trip), clamped
    const float w = add(time, add(mul(env, envDepth), mul(lfo, lfoDepth)));
    return mul(w > 5.0f ? 5.0f : (-5.0f > w ? -5.0f : w), waveFactor);       // 0x894f3c90: with Vari on, as it always is here
}

float xtOscFormantRatio(float formant, float env, float envDepth, float lfo, float lfoDepth, float waveFactor) {
    using namespace xtf;
    const float r = xtOscExp2(add(formant, add(mul(env, envDepth), mul(lfo, lfoDepth))));
    return mul(r > 2.0f ? 2.0f : (0.5f > r ? 0.5f : r), waveFactor);
}

float xtWaveLoopRate(int tenths) { return xtOscExp2(xtf::div(xtf::flt(tenths), 12000.0f)); }

XtWaveTune xtWaveTune(int headerCents, int fine, int tune) {
    using namespace xtf;
    XtWaveTune t;
    const float hundredth = std::bit_cast<float>(0x3c23d709u);
    t.offset = add(flt(headerCents), mul(flt(fine), hundredth));              // FMAC
    t.detune = mul(flt(tune), hundredth);
    const float f = xtOscExp2(mul(-flt(tune), std::bit_cast<float>(0x370bcf65u)));
    t.factor = f > 0.0f ? f : 1.0f;
    return t;
}

int xtPitch10(int key, int coarse, int kf, int fine) {
    const int k = (uint8_t)key, c = (int16_t)coarse, f = (int16_t)kf;
    if (f == 0) return (60 + c) * 1000 + fine;
    if (f == 1000) return (k + c) * 1000 + fine;
    return (60 + c) * 1000 + (k - 60) * f + fine;
}

float xtPitchCents(int key, int coarse, int kf, int fine, int origKey, bool robot) {
    using namespace xtf;
    // the Original Key less the wave's shift (+0x88, +0x85: 0 here), ×1000
    const int ref = robot ? 69000 : (int16_t)origKey * 1000;
    const float c = div(flt(xtPitch10(key, coarse, kf, fine) - ref), 10.0f);
    return c > 6000.0f ? 6000.0f : (-6000.0f > c ? -6000.0f : c);
}

void xtOscSetPitchRatios(const float* r) {
    for (int i = 0; i < 127; ++i) T.pitchRatio[i] = r[i];
    T.pitchRatios = true;
}

// expf (0x89531a28)
static float fwExpf(float x) {
    using namespace xtf;
    const uint32_t u = std::bit_cast<uint32_t>(x);
    if (x != x) return std::bit_cast<float>(0x7fc00001u);
    if (x == 0.0f) return 1.0f;
    if ((int)((u >> 23) & 0xff) - 127 >= 15) return (u & 0x80000000u) ? 0.0f : std::bit_cast<float>(0x7f800000u);
    const float y = mul(x, std::bit_cast<float>(0x3fb8aa3bu));                    // log2 e
    const uint32_t yu = std::bit_cast<uint32_t>(y);
    float n = (yu & 0x7f800000u) < 0x4b000000u ? flt(ftrc(y)) : y;
    n = std::bit_cast<float>(std::bit_cast<uint32_t>(n) | (yu & 0x80000000u));    // −0 for y in (−1, 0)
    float f = sub(y, n);
    int e = ftrc(n);
    const uint32_t fu = std::bit_cast<uint32_t>(f);
    if ((int)((fu >> 23) & 0xff) - 127 >= -1) {                                  // |f| ≥ ½: one step toward 0
        if (fu & 0x80000000u) { e -= 1; f = add(f, 1.0f); }
        else { e += 1; f = add(f, -1.0f); }
    }
    const float t = mul(f, std::bit_cast<float>(0x3f317218u));                    // ln 2
    float p = T.expP[0], q = T.expQ[0];
    for (int i = 1; i < 7; ++i) p = add(mul(p, t), T.expP[i]);
    for (int i = 1; i < 7; ++i) q = add(mul(q, t), T.expQ[i]);
    const float r = div(p, q);
    const uint32_t ru = std::bit_cast<uint32_t>(r), sgn = ru & 0x80000000u;      // the exponent moved by e (0x89532ea8)
    const int ef = (int)((ru >> 23) & 0xff), ne = ef + e;
    if (ef == 255) return (ru & 0x7fffffu) ? std::bit_cast<float>(0x7fc00001u) : r;
    if (ef == 0) return std::bit_cast<float>(sgn);
    if (ne > 0 && ne < 255) return std::bit_cast<float>(sgn | (uint32_t)ne << 23 | (ru & 0x7fffffu));
    return std::bit_cast<float>(e < 0 ? sgn : sgn | 0x7f800000u);
}

float xtOscPow2(float y) {
    using namespace xtf;
    if (y == 0.0f) return 1.0f;
    return fwExpf(mul(std::bit_cast<float>(0x3f317219u), y));                     // the firmware's logf(2)
}

float xtPitchRatio(int pitch, int ctrl, int beam) {
    using namespace xtf;
    // knob + modulation + controller·63/12000, within ±63
    if (ctrl == 0 && beam == 0) {
        const int p = clamp63((int16_t)pitch);
        if (T.pitchRatios) return T.pitchRatio[p + 63];
        return xtOscPow2(add(div(0.0f, 127.0f), div(xtPitchDepthCents(flt(p)), 1200.0f)));
    }
    float x = add(div(mul(flt((int16_t)ctrl), 63.0f), 12000.0f), flt((int16_t)pitch));
    x = x > 63.0f ? 63.0f : (-63.0f > x ? -63.0f : x);
    return xtOscPow2(add(div(flt(beam), 127.0f), div(xtPitchDepthCents(x), 1200.0f)));
}

// ── The Matrix ──────────────────────────────────────────────────────────

void xtOscSetMatrixTables(const uint8_t* slots, const int16_t* sens) {
    std::memcpy(T.mxSlot, slots, sizeof T.mxSlot);
    std::memcpy(T.mxSens, sens, sizeof T.mxSens);
    T.mxReady = true;
}

// The source's routine (0x894e6940)
int xtMatrixValue(int source, const XtMatrixInputs& in) {
    const auto value = [](int x) { return (int)T.mxValue[x & 0xff]; };
    // an assigned controller, through the curve (0x894e6b10 and the like); 0 or 32: none
    const auto assigned = [&](int i) { const int n = in.assign[i]; return n == 0 || n == 32 ? 0 : value(in.cc[n]); };
    // +PAD: both ways from the middle of the controller (0x894e6d30, 0x894e6de0), the value 0 itself nothing
    const auto fromMiddle = [&](int i) {
        const int n = in.assign[i];
        if (n == 0 || n == 32) return 0;
        const int x = in.cc[n];
        if (x == 0) return 0;
        return x >= 64 ? value((x - 64) * 127 / 63) : -value((64 - x) * 127 / 63);
    };
    switch (source) {
    case 0: case 32: return 0;
    case 96: return (int16_t)(in.bender - 8192);                                  // BEND (0x894e6ac0)
    case 97: return value(std::max(in.pressure, in.poly[in.polyKey & 127]));      // AFT (0x894e6ae0)
    case 98: return fromMiddle(2);                                                // +PAD-X
    case 99: return fromMiddle(3);                                                // +PAD-Y
    case 100: return assigned(2);                                                 // PAD-X
    case 101: return assigned(3);                                                 // PAD-Y
    case 102: return value((127 - in.pad) & 0xff);                                // TRIP-R (0x894e6c60)
    case 103: return assigned(0);                                                 // BEAM-L
    case 104: return assigned(1);                                                 // BEAM-R
    case 105: return assigned(4);                                                 // KNOB1
    case 106: return assigned(5);                                                 // KNOB2
    case 107: return value(in.velocity);                                          // VELO (0x894e6ca0)
    case 108: return (in.key & 0xff) * 122 - 7320;                                // KEYF (0x894e6c80): 0 at key 60
    default: return source > 0 && source < 96 ? value(in.cc[source]) : 0;         // a controller (0x894e6aa0)
    }
}

bool xtMatrixSums(const XtMatrixControl* m, const XtMatrixInputs& in, int16_t* slots) {
    std::memset(slots, 0, kXtMatrixSlots * sizeof(int16_t));
    if (!T.mxReady) return false;
    int32_t sum[kXtMatrixSlots] = {};
    bool any = false;
    for (int i = 0; i < 8; ++i) {
        const int source = m[i].source;
        if (source <= 0 || source > 108) continue;
        const int value = xtMatrixValue(source, in);
        for (int j = 0; j < 2; ++j) {
            const int dest = m[i].dest[j], sens = m[i].sens[j];
            if (dest <= 0 || dest >= kXtMatrixSlots || sens == 0 || sens < -63 || sens > 63) continue;
            const int slot = T.mxSlot[dest], limit = T.mxLimit[slot];
            int32_t t = (value * (int32_t)T.mxSens[dest * 127 + sens + 63]) >> 13;
            t = t > limit ? limit : t < -limit ? -limit : t;
            sum[slot] += t;
            any = true;
        }
    }
    if (!any) return false;
    any = false;
    for (int d = 1; d < kXtMatrixSlots; ++d) {
        const int limit = T.mxLimit[d];
        const int32_t x = sum[d] > limit ? limit : sum[d] < -limit ? -limit : sum[d];
        slots[d] = (int16_t)x;
        any = any || x != 0;
    }
    return any;
}

float xtPitchTarget(float cents, float env, float envDepth, float lfo, float lfoDepth, float ratio,
                    float ramp, float offset, float rate, float detune) {
    using namespace xtf;
    constexpr float kPerCent = 0x1.b4e81ap-11f;           // 1/1200 as rom.2 stores it (0x3a5a740d)
    float c = add(mul(env, envDepth), cents);              // fmac: product, then sum
    c = add(mul(lfo, lfoDepth), c);
    c = add(add(c, ramp), offset);
    c = c > 6000.0f ? 6000.0f : (-6000.0f > c ? -6000.0f : c);
    float r = mul(mul(xtOscExp2(mul(c, kPerCent)), ratio), rate);
    r = r > 32.0f ? 32.0f : (-32.0f > r ? -32.0f : r);
    return mul(r, xtOscExp2(mul(-detune, kPerCent)));
}

float xtOscSmooth(float cur, float target) {
    using namespace xtf;
    return add(mul(sub(target, cur), 0.699999988f), cur);  // 0x3f333333
}

int xtNoteCoarse(const XtTuning& t, int oscCoarse) {
    // the system's key shift (byte at part base + 0xc202) and the Multi Step Modulator: 0
    return (int16_t)((int8_t)t.coarse + (int8_t)oscCoarse);
}

int xtNoteFine(const XtTuning& t, int key, int oscFine, int bend, int random) {
    // the part's shorts as the updater stores them (×10); the system's
    // Master Tune (short at part base + 0xc200) and the Multi Step Modulator: 0
    const int scale = t.scaleOn ? (int16_t)(t.scale[(uint8_t)key % 12] * 10) : 0;
    return scale + (int16_t)(t.fine * 10) + (int16_t)(oscFine * 10) + bend + random;
}

int xtPitchBend(int bender, int upSemis, int downSemis) {
    const int b = (int16_t)(uint16_t)(bender + 0xe000);
    const uint32_t up = (uint16_t)(upSemis * 1000), down = (uint16_t)(downSemis * 1000);
    if (b == 0) return 0;
    if (b > 0) return (int)(((uint32_t)b * up & 0x1fffffffu) >> 13);
    return -(int)((((uint32_t)-b & 0xffffu) * down & 0x1fffffffu) >> 13);
}

int xtRandomPitchDepth(int index) {
    if (index <= 0) return 0;
    if (index <= 10) return index * 10;
    if (index <= 19) return (index - 9) * 100;
    if (index <= 29) return (index - 18) * 1000;
    return 12000;
}

int XtPitchRandom::next(int depth10) {
    const int d = (int16_t)depth10;
    if (d == 0) return 0;
    x = (int16_t)(x * 0x497d + 1);
    return (int16_t)((((uint32_t)x * (uint32_t)d) & 0x7fffffffu) >> 15);
}

XtPortaSettings xtPortaSettings(bool on, int type, int time, int veloSens, int velocity) {
    XtPortaSettings st;
    st.on = on;
    st.type = type ? 1 : 0;
    constexpr int64_t M = (int32_t)0x82061029;     // the reciprocal multiply for /16129 (127²)
    int v = velocity & 0xff, sens = (int16_t)veloSens;
    if (0 > sens) { v = 127 - v; sens = -sens; }
    int k = time & 0xff;                            // Time + the Multi Step Modulator's (0), as a byte
    if (k > 127) k = 127;
    int32_t t;
    if (k == 1) t = 1;
    else {
        const int32_t x = (int32_t)((uint32_t)k * (uint32_t)k * 10000u);
        t = (int32_t)((x * M) >> 32) + x;
        t >>= 13;
        t += (int32_t)((uint32_t)t >> 31);
    }
    // t·v²·sens in 32 bits (mul.l), divided by 258064 the same way
    uint32_t y = (uint32_t)(int16_t)sens * (uint32_t)(v & 0xff);
    y *= (uint32_t)(v & 0xff);
    y *= (uint32_t)(int32_t)(int16_t)t;
    int32_t d = (int32_t)(((int64_t)(int32_t)y * M) >> 32) + (int32_t)y;
    d >>= 17;
    d += (int32_t)((uint32_t)d >> 31);
    int32_t r = (int16_t)(int32_t)((uint32_t)(int16_t)t - (uint32_t)d);
    if (0 > r) r = 0;
    st.timeMs = (float)(uint16_t)r;
    return st;
}

void XtPitchRamp::step() {
    using namespace xtf;
    float T = type == 1 ? timeMs : div(mul(std::fabs(span), timeMs), 1200.0f);
    if (T == 0.0f) T = 1.0f;
    inc = div(655360.0f, T);
    if (!(65536.0f > inc)) inc = 65536.0f;
}

void XtPitchRamp::start(float from, float to, const XtPortaSettings& st) {
    on = st.on;
    timeMs = st.timeMs;
    type = st.type;
    restart(from, to);
}

void XtPitchRamp::update(const XtPortaSettings& st) {
    on = st.on;
    timeMs = st.timeMs;
    step();
}

void XtPitchRamp::restart(float from, float to) {
    using namespace xtf;
    state = 1;
    span = sub(to, from);
    phase = 0.0f;
    step();
    if (span == 0.0f) phase = 65536.0f;
    if (65536.0f > phase && timeMs != 0.0f) cur = mul(add(div(phase, 65536.0f), -1.0f), span);
    else { state = 3; cur = 0.0f; }
    active = on;
}

int xtKeyFollowKey(int key, int coarse, int kf) {
    const int c = (int16_t)coarse, f = (int16_t)kf, k = (uint8_t)key;
    int r;
    if (f == 0) r = 60 + c;
    else if (f == 1000) r = k + c;
    else r = ((60 + c) * 1000 + f * (k - 60) + 999) / 1000;
    return r < 0 ? 0 : r > 127 ? 127 : r;
}

void XtPitchRamp::tick(int n) {
    using namespace xtf;
    if (!active) return;
    if (state > 3) { state = 3; cur = 0.0f; return; }
    if (state == 1) { state = 2; return; }
    if (state == 3) { cur = 0.0f; return; }
    if (state != 2) return;
    phase = add(mul(inc, flt((int16_t)n)), phase);    // fmac
    if (!(65536.0f > phase)) { state = 3; cur = 0.0f; return; }
    cur = mul(add(div(phase, 65536.0f), -1.0f), span);
}

// 0x894f4230
void XtTripPad::touch(bool down) {
    if (down) { on_ = true; return; }
    on_ = false;
    dir = 0;
    angleWas = angleNow = -1;
    radius_ = 127;                                  // the handler's, after it
}

// 0x894f42b0
int XtTripPad::angle(int px, int py) const {
    const int a = px - 64, b = py - 64;
    int v;
    if (a > 0) {
        if (b > 0) { v = (int8_t)T.padAngle[a][b][1]; v = v == 0 ? 0 : 0x80 - v; }
        else v = 0x20 - (int8_t)T.padAngle[-b][a][1];
    } else {
        if (b > 0) v = 0x60 - (int8_t)T.padAngle[b][-a][1];
        else v = 0x40 - (int8_t)T.padAngle[-a][-b][1];
    }
    return v * 4;
}

// 0x894f42b0, the same entry's first byte
int XtTripPad::distance(int px, int py) const {
    const int a = px - 64, b = py - 64;
    if (a > 0) return (int8_t)(b > 0 ? T.padAngle[a][b][0] : T.padAngle[-b][a][0]);
    return (int8_t)(b > 0 ? T.padAngle[b][-a][0] : T.padAngle[-a][-b][0]);
}

// 0x894f43b0
int XtTripPad::delta() {
    int a = angleWas;
    const int b = angleNow;
    if (a == -1 || a == b) return 0;
    int d = b - a;
    if (d > 256) d -= 512;
    if (-256 > d) d += 512;
    int next;
    if (dir == 0) next = b == 0 ? (a >= 256 ? 1 : -1) : (d >= 0 ? 1 : -1);
    else if (d < 0) {
        if (-d > 0x40) { pending = 0; return 0; }
        if (dir == 1 && pending >= 0) { pending = d; return 0; }
        a -= pending;
        next = -1;
    } else {
        if (d > 0x40) { pending = 0; return 0; }
        if (dir == -1 && pending <= 0) { pending = d; return 0; }
        a -= pending;
        next = 1;
    }
    dir = next;
    pending = 0;
    const int st = T.padSteps[2];
    if (dir < 0) a += T.padOffset[2] + 1;
    a = (int32_t)((uint32_t)a * (uint32_t)st) >> 9;
    a = (int32_t)((uint32_t)a << 9) / st;
    int e = (a >= b ? a - b : b - a) + 512;
    e &= 511;
    if (e > 256) e = 512 - e;
    const int n = (int32_t)((uint32_t)e * (uint32_t)st) >> 9;
    return dir < 0 ? -n : n;
}

// 0x894d8360, the first controller
void XtTripPad::setX(int value) {
    const int v = (int8_t)value;
    if (on_ && 0 >= v) touch(false);
    else x = v;
}

// 0x894d8360, the second, and 0x894f4080
bool XtTripPad::setY(int value, int& step) {
    const int v = (int8_t)value;
    if (!on_) {
        if (v > 0) { y = v; if (x > 0) touch(true); }
        return false;
    }
    if (0 >= v) { touch(false); return false; }
    y = v;
    angleNow = angle(x, y);
    radius_ = distance(x, y);
    const int d = delta();
    angleWas = angleNow;
    if (d == 0) return false;
    step = d;
    return true;
}

int xtVelSens(int s) {
    if (-32 > s) return -(100 + (-32 - s) * 100 / 31);
    if (0 > s) return -(-s * 100 / 32);
    if (32 >= s) return s * 100 / 32;
    return 100 + (s - 32) * 100 / 31;
}

int xtVelCurve(int c) { return c >= 1 && c <= 7 ? c - 1 : 7; }

int xtVelCurveValue(int velocity, int sens, int curve) {
    if (sens == 0 || curve >= 7 || curve < 0 || !T.ok) return 0x8000;
    int s;
    if (sens > 0) s = sens >= 200 ? 0x10000 : T.velSens[sens];
    else s = -200 < sens ? -(int)T.velSens[-sens] : -0x10000;
    const int v = velocity < 0 ? 0 : velocity > 127 ? 127 : velocity;
    int r = (s * (256 - T.velCurve[curve][v])) >> 8;
    r += 0x8000;
    if (s > 0) r -= s;
    return r > 0x8000 ? 0x8000 : r < 0 ? 0 : r;
}

float xtVelGain(int velocity, int patchSens, int patchCurve) {
    using namespace xtf;
    const float c = div(flt(xtVelCurveValue(velocity, xtVelSens(patchSens), xtVelCurve(patchCurve))), 32768.0f);
    return mul(c, c);
}

void xtOscSetWaveGains(const float* g) {
    for (int i = 0; i < 25; ++i) T.waveGain[i] = g[i];
    T.waveGains = true;
}

void xtOscSetOutGains(const float* g) {
    for (int i = 0; i < 97; ++i) T.outGain[i] = g[i];
    T.outGains = true;
}

float xtOscLevel(int level, int kf, int key, float velGain) {
    using namespace xtf;
    return mul(div((float)T.level[levelAtKey(level, kf, key)], 32768.0f), velGain);
}

XtTvaBlock xtTvaBlock(const XtTvaKnobs& k, int key, float velGain) {
    using namespace xtf;
    const auto frac = [](const uint16_t* t, int i) { return div((float)t[i], 32768.0f); };
    const auto cc = [](int x) { return x > 127 ? 127 : x < 0 ? 0 : x; };
    XtTvaBlock b;
    float panL, panR;
    if (k.on) {
        b.level = mul(mul(mul(frac(T.level, cc(k.cc7)), frac(T.level, levelAtKey(k.level, k.levelKF, key))), frac(T.level, cc(k.cc11))), velGain);
        b.lfoDepth = xtOscLevelLfoDepth(k.levelLfo);
        b.panLfoDepth = xtOscLevelLfoDepth(k.panLfo);
        // CC 10 moves the Pan toward the end it points at, in proportion to the way left
        const int p = panAtKey(k.pan, k.panKF, key), c = cc(k.cc10);
        const int at = c >= 64 ? p + (c - 64) * (127 - p) / 63 : p - ((p * (64 - c)) >> 6);
        panL = frac(T.pan, 127 - at);
        panR = frac(T.pan, at);
    } else {                                           // the Switch off: the controllers' level, centred
        b.level = mul(frac(T.level, cc(k.cc7)), frac(T.level, cc(k.cc11)));
        panL = frac(T.pan, 63);
        panR = frac(T.pan, 64);
    }
    const float s = frac(T.level, cc(k.send));
    const int pair = k.assign == 0 ? XtBusMultiL : k.assign == 2 && k.parallel ? XtBusDirL : XtBusMainL;
    b.bus[XtBusMultiL] = b.bus[XtBusMultiR] = 0.0f;
    b.bus[pair] = mul(s, panL);
    b.bus[pair + 1] = mul(s, panR);
    b.bus[XtBusReverb] = mul(frac(T.level, cc(k.cc91)), frac(T.level, cc(k.reverbSend)));
    b.bus[XtBusChorus] = mul(frac(T.level, cc(k.cc93)), frac(T.level, cc(k.chorusSend)));
    const int db = k.outGain > 48 ? 48 : k.outGain < -48 ? -48 : k.outGain;
    const float g = T.outGains ? T.outGain[db + 48] : (float)std::pow(2.0, (double)div(flt(db), 6.0f));
    for (float& x : b.bus) x = mul(x, g);
    return b;
}

float xtOscLevelLfoDepth(int d) {
    using namespace xtf;
    const int x = clamp63((int16_t)d);
    const float v = div(flt(x), 63.0f);
    return mul(x < 0 ? -v : v, v);
}

float xtOscWaveGainFactor(int db) {
    using namespace xtf;
    db = db > 12 ? 12 : db < -12 ? -12 : db;
    return T.waveGains ? T.waveGain[db + 12] : (float)std::pow(2.0, (double)div(flt(db), 6.0f));
}

float xtOscGain(int db) {
    using namespace xtf;
    const float g = xtOscWaveGainFactor(db);
    // × level curve(+0x84)/32768 × level curve(+0x86)/32768, both full
    return mul(mul(div((float)T.level[127], 32768.0f), g), div((float)T.level[127], 32768.0f));
}

float xtOscGainTarget(float gain, float level, float env, float lfo, float lfoDepth) {
    using namespace xtf;
    float a = add(mul(lfo, lfoDepth), 1.0f);                         // fmac: product, then sum
    a = mul(a, mul(env, level));
    a = a > 1.0f ? 1.0f : (-1.0f > a ? -1.0f : a);
    return mul(gain, a);
}
// The check of all this against the firmware, xt_osc, is XtOscCheck.h and its three files (XT_OSC_MAIN; from v673).
