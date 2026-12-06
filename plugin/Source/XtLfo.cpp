// The XT's LFO — see XtLfo.h.  Single precision as the SH-4 computes it
// (XtFloat.h).
#include "XtLfo.h"
#include "XtFloat.h"

#include <cmath>
#include <cstdio>

namespace {

constexpr uint32_t kRomBase = 0x89300000;
constexpr uint32_t kRateTab = 0x897ced34;    // float ×128: rate knob → Hz (0x894e0290)
constexpr uint32_t kOffsetTab = 0x897d1c38;  // float ×5: −1, −0.5, 0, +0.5, +1 (0x894f12e4)
// The sine table lives in .data (RAM 0x8987af24, 257 floats); its image in
// rom.2 starts at the same offset into .data.
constexpr uint32_t kDataRom = 0x89834018, kDataRam = 0x8985858c;
constexpr uint32_t kSineRam = 0x8987af24;
constexpr uint32_t kClockTab = 0x897cfeb8;   // u16 ×17: a note value's clocks, 3…192 (0x894e0290)

struct Tables {
    float rate[128], offset[5], sine[257];
    uint16_t clocks[17];
    bool ok = false;
} T;

template <class V> bool readAt(FILE* f, uint32_t addr, V* v, size_t n) {
    return std::fseek(f, (long)(addr - kRomBase), SEEK_SET) == 0 && std::fread(v, sizeof(V), n, f) == n;
}

constexpr float kFull = 131072.0f;

} // namespace

bool xtLfoLoadTables(const char* romPath) {
    T.ok = false;
    FILE* f = romPath ? std::fopen(romPath, "rb") : nullptr;
    if (!f) return false;
    const bool ok = readAt(f, kRateTab, T.rate, 128) && readAt(f, kOffsetTab, T.offset, 5)
                 && readAt(f, kSineRam - kDataRam + kDataRom, T.sine, 257)
                 && readAt(f, kClockTab, T.clocks, 17);
    std::fclose(f);
    if (!ok) return false;
    // Sanity: rates rise; the offsets are −1…+1; the sine table is a cycle; the clocks rise.
    for (int i = 1; i < 128; ++i)
        if (!(T.rate[i] > T.rate[i - 1])) return false;
    for (int i = 1; i < 17; ++i)
        if (T.clocks[i] <= T.clocks[i - 1]) return false;
    if (T.clocks[0] != 3 || T.clocks[16] != 192) return false;
    if (T.offset[0] != -1.0f || T.offset[2] != 0.0f || T.offset[4] != 1.0f) return false;
    if (T.sine[0] != 0.0f || T.sine[64] != 1.0f || T.sine[192] != -1.0f) return false;
    T.ok = true;
    return true;
}

bool xtLfoTablesLoaded() { return T.ok; }

XtLfoParams xtLfoConvert(int wave, int rate, int offset, int delay, int fadeMode, int fade, bool keySync) {
    using namespace xtf;
    static const int waveMap[8] = { 1, 0, 2, 3, 6, 4, 5, 7 };     // 0x894e0010
    auto c127 = [](int v) { return v < 0 ? 0 : v > 127 ? 127 : v; };
    auto ms = [&](int k) { const float u = div(flt(c127(k)), 127.0f); return mul(mul(u, u), 10000.0f); };
    XtLfoParams p;
    p.wave = waveMap[wave & 7];
    if (rate >= 128) {                                                  // a note value (0x894e0290)
        p.sync = 1;
        p.rate = flt(T.clocks[rate > 144 ? 16 : rate - 128]);
    } else p.rate = T.rate[c127(rate)];
    p.delayMs = ms(delay);
    p.fadeMs = ms(fade);
    p.keySync = keySync ? 1 : 0;
    p.offset = offset >= 0 && offset <= 4 ? offset : 2;                 // 0x894e0210
    p.fadeMode = fadeMode >= 1 && fadeMode <= 3 ? fadeMode : 0;
    return p;
}

// ── the delay/fade base ──────────────────────────────────────────────────────

// 0x894f0520: fade in from 0 (ON <<, OFF <<) or out from full (>>)
void XtLfo::setDir(int down) {
    if (!down) { dir = 1; rest = 0.0f; target = kFull; }
    else { dir = -1; rest = kFull; target = 0.0f; }
}

// 0x894f04d0
void XtLfo::fadeStart() {
    amp = rest;
    state = delay == 0.0f ? (tIn == 0.0f ? 3 : 2) : 1;
}

// 0x894f05d0
void XtLfo::fadeTick(int n) {
    using namespace xtf;
    float a = amp;
    switch (state) {
    case 0: a = rest; break;
    case 1:
        count = (int16_t)(count + (int16_t)(n * 10));
        if (!(delay > flt(count))) state = 2;
        break;
    case 2:
        a = add(mul(flt(n), rIn), a);                              // fmac
        if (0.0f > rIn) { if (target > a) { a = target; state = 3; } }
        else if (a > target) { a = target; state = 3; }
        break;
    case 3: a = target; state = 3; break;
    case 4:
        a = add(mul(flt(n), rOut), a);
        if (0.0f > rOut) { if (rest > a) { a = rest; state = 5; } }
        else if (a > rest) { a = rest; state = 5; }
        break;
    default: a = rest; break;
    }
    amp = a > kFull ? kFull : (0.0f > a ? 0.0f : a);
}

// ── the LFO ──────────────────────────────────────────────────────────────────

// 0x894f1320: rate·65535/100 phase per tick, 1…65535.  On a note value, the distance
// to the clock's phase over the ticks in the time between clocks.
float XtLfo::rate() const {
    using namespace xtf;
    float v;
    if (p.sync) {
        const float per = mul(d8c, 100.0f);
        v = ph > t88 ? div(add(sub(65535.0f, ph), t88), per) : div(sub(t88, ph), per);
    } else v = div(mul(p.rate, 65535.0f), 100.0f);
    if (v > 65535.0f) return 65535.0f;
    if (1.0f > v) return 1.0f;
    return v;
}

// 0x894f4cd0: the logistic map, x ← 3.997·x·(1 − x); returns 2x − 1
float XtLfo::chaos() {
    using namespace xtf;
    const float nx = mul(mul(sub(1.0f, x), x), 0x1.ff9db0p+1f);   // 3.997 as rom.2 stores it (0x407fced8)
    x = nx;
    return add(mul(nx, 2.0f), -1.0f);
}

namespace {
// A note value's clocks as the note-on keeps them (0x8952f73c, then within 3…192): the table's are in range
float clocksOf(float r) { return r > 192.0f ? 192.0f : 3.0f > r ? 3.0f : r; }
// The time between clocks a clock leaves (0x894f0fd0, 0x894f0af0), within 0.01…0.125 s
float clockSeconds(float dt) { return dt > 0.125f ? 0.125f : 0x1.47ae12p-7f > dt ? 0x1.47ae12p-7f : dt; }
}

// 0x894f0cf0 → 0x894f0bf0
void XtLfo::noteOn(const XtLfoParams& prm, float seed, float tempo) {
    using namespace xtf;
    x = seed;
    ph = 0.0f;
    prev = hold = 0.0f;                                            // as the constructor leaves them
    t74 = tempo;
    XtLfoParams q = prm;
    if (q.sync) {
        q.rate = clocksOf(q.rate);
        s84 = div(65535.0f, q.rate);
        t88 = 0.0f;
        c94 = 0;
        d8c = div(div(60.0f, tempo), 24.0f);
    }
    start(q);
}

void XtLfo::noteOnFree(const XtLfoParams& prm, float seed, XtLfoFree& free, float tempo) {
    x = seed;
    free.setRate(prm, tempo);
    ph = free.phase();
    s84 = free.step;
    t88 = free.target;
    d8c = free.dt;
    w90 = free.wrap;
    c94 = free.count;
    t74 = free.tempo;
    prev = hold = 0.0f;
    start(prm);
    free.clocked = prm.sync != 0;                                  // 0x894f16d0, 0x894f1750
}

void XtLfo::noteOnFollow(const XtLfoParams& prm, const XtLfo& other) {
    x = other.x;
    ph = other.ph;
    prev = other.prev;
    hold = other.hold;
    t74 = other.t74;
    s84 = other.s84;
    t88 = other.t88;
    d8c = other.d8c;
    w90 = other.w90;
    c94 = other.c94;
    start(prm);
}

// 0x894f0a30: the rate of the note that takes it; on a note value also its clocks and
// the time between clocks at the note's tempo.  The clock's phase and count run on.
void XtLfoFree::setRate(const XtLfoParams& p, float t) {
    using namespace xtf;
    sync = p.sync;
    tempo = t;
    rateHz = p.rate;
    if (sync) {
        rateHz = clocksOf(rateHz);
        step = div(65535.0f, rateHz);
        dt = div(div(60.0f, tempo), 24.0f);
    }
}

// 0x894f09b0, the rate by 0x894f08f0
void XtLfoFree::tick(int n) {
    using namespace xtf;
    float v = sync ? div(65535.0f, mul(mul(dt, rateHz), 100.0f)) : div(mul(rateHz, 65535.0f), 100.0f);
    if (v > 65535.0f) v = 65535.0f;
    else if (1.0f > v) v = 1.0f;
    float pn = add(mul(flt(n), v), ph);                            // fmac
    if (sync && !(target > pn) && wrap == 0) pn = target;
    if (pn > 65535.0f) { pn = add(pn, -65535.0f); wrap = 0; }
    ph = pn;
}

// 0x894f0af0
void XtLfoFree::clock(float d) {
    using namespace xtf;
    if (!clocked) return;
    float c = flt(++count);
    if (!(rateHz > c)) { count = 0; wrap = 1; c = 0.0f; }
    target = mul(step, c);
    dt = clockSeconds(d);
}

// 0x894f0fd0
void XtLfo::clock(float d) {
    using namespace xtf;
    if (!p.sync) return;
    float c = flt(++c94);
    if (!(p.rate > c)) { c94 = 0; w90 = 1; c = 0.0f; }
    t88 = mul(s84, c);
    d8c = clockSeconds(d);
}

void XtLfo::start(const XtLfoParams& prm) {
    using namespace xtf;
    p = prm;
    // the base as constructed (0x894f04a0)
    state = 0; tIn = tOut = 0.0f; amp = kFull; count = 0; delay = 0.0f; dir = 1; rest = 0.0f; target = kFull;
    // trigger: direction by fade mode, then the times
    setDir(p.fadeMode == 1 || p.fadeMode == 3);
    setTimes();
    // ON modes start the delay/fade now, OFF modes at note-off (0x894f0860)
    if (p.fadeMode <= 1) fadeStart(); else state = 0;
    active = true;
    tick(0);
}

// 0x894f05a0, 0x894f0570, 0x894f0560: the fade rates per tick for the
// current direction, and the delay
void XtLfo::setTimes() {
    using namespace xtf;
    auto perTick = [](float t) { return t == 0.0f ? kFull : div(kFull, div(t, 10.0f)); };
    tIn = p.fadeMs;  rIn = mul(perTick(p.fadeMs), flt(dir));
    tOut = p.fadeMs; rOut = mul(-perTick(p.fadeMs), flt(dir));
    delay = p.delayMs;
}

// 0x894f0f40
void XtLfo::update(const XtLfoParams& prm) {
    const int keep = p.keySync, mode = p.fadeMode, sync = p.sync;   // the note-off goes by the mode as at note-on (+0x2c)
    p = prm;
    p.keySync = keep;
    p.fadeMode = mode;
    p.sync = sync;                                   // so a rate moved across 127 is read in the note's own way
    setTimes();
    if (sync) s84 = xtf::div(65535.0f, p.rate);
}

// 0x894f0810
void XtLfo::noteOff() {
    if (!active) return;
    active = false;
    if (p.fadeMode >= 2) fadeStart();
}

// 0x894f1050
void XtLfo::tick(int n) {
    using namespace xtf;
    const float old = ph;
    float pn = add(mul(flt(n), rate()), old);                       // fmac
    if (p.sync && !(t88 > pn) && w90 == 0) pn = t88;
    if (pn > 65535.0f) { pn = add(pn, -65535.0f); w90 = 0; }
    ph = pn;
    const int u = ftrc(ph) & 0xffff;
    float v;
    switch (p.wave) {
    case 0:   // triangle
        if (u < 0x4000) v = flt(u);
        else if (u < 0xc000) v = sub(32768.0f, flt(u));
        else v = add(flt(u), -65535.0f);
        v = div(v, 16384.0f);
        break;
    case 1: { // sine, from the table
        const int i = u >> 8;
        const float a = T.sine[i], b = T.sine[i + 1];
        v = add(mul(mul(sub(b, a), flt(u & 0xff)), 0.00390625f), a);
        break;
    }
    case 2: v = div(flt(u - 0x8000), 32768.0f); break;            // saw
    case 3: v = u >= 0x8000 ? -1.0f : 1.0f; break;                 // square
    case 4:   // trapezoid
        if (u <= 0x2000) v = div(flt(u), 8192.0f);
        else if (u <= 0x6000) v = 1.0f;
        else if (u < 0xa000) v = div(sub(32768.0f, flt(u)), 8192.0f);
        else if (u < 0xe000) v = -1.0f;
        else v = div(add(flt(u), -65535.0f), 8192.0f);
        break;
    case 5:   // sample and hold: a new value each cycle
        if (old > flt(u)) hold = chaos();
        v = hold;
        break;
    case 6:   // random: to a new value each cycle, linearly
        if (old > flt(u)) { prev = hold; hold = chaos(); }
        v = add(div(mul(sub(hold, prev), flt(u)), 65536.0f), prev);
        break;
    case 7: v = chaos(); break;                                    // chaos
    default: v = 0.0f; break;
    }
    v = add(v, T.offset[p.offset]);
    fadeTick(n);
    o = mul(div(amp, kFull), v);
}
