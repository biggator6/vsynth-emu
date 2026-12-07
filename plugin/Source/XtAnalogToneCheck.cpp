// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): both voices in a tone: OSC 2's converter, the tone's rig and compares, the MOD's.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

uint32_t XtAnalogCheck::envAt(uint32_t e) {
    return TN + 0x1780 + 0x70 * e;
}
uint32_t XtAnalogCheck::lfoAt(uint32_t l) {
    return TN + 0x1da0 + 0x98 * l;
}

std::vector<XtAnalogCheck::Field> XtAnalogCheck::floats(const XtAnalogOsc& o) {
    std::vector<Field> f = { { 0x144, o.ratio() }, { 0x154, o.gainTarget() }, { 0x158, o.gain() }, { 0x1c0, o.fatTarget() }, { 0x1c4, o.fat() }, { 0x1c8, o.pwTarget() },
        { 0x1cc, o.pw() }, { 0x1d0, o.decay() }, { 0x1d4, o.phase() }, { 0x1d8, o.impact() }, { 0x1e0, o.edge() }, { 0x1e4, o.hqLevel() }, { 0x1ec, o.subPwTarget() },
        { 0x1f0, o.subPw() }, { 0x1f4, o.laStep() }, { 0x1f8, o.subStep() }, { 0x1fc, o.subPhase() }, { 0x200, o.subLevelTarget() }, { 0x204, o.subLevel() },
        { 0x208, o.rampEnd() }, { 0x210, o.rampEnd2() }, { 0x218, o.laPhase2() }, { 0x21c, o.laPhase3() }, { 0x224, o.laSteepTarget() }, { 0x228, o.laSteep() },
        { 0x22c, o.laSteep2Target() }, { 0x230, o.laSteep2() }, { 0x234, o.steepTarget() }, { 0x238, o.steep() }, { 0x23c, o.steep2Target() }, { 0x240, o.steep2() },
        { 0x24c, o.detuneTarget() }, { 0x250, o.detune() }, { 0x254, o.mixTarget() }, { 0x258, o.mix() }, { 0x274, o.fbState() } };
    for (int i = 0; i < 6; ++i) f.push_back({ 0x25c + 4 * (uint32_t)i, o.sidePhase(i) });
    return f;
}

bool XtAnalogCheck::fieldsSame(int n) {
    const uint32_t Vn = tv[n];
    const XtAnalogOsc& o = to[n];
    bool ok = c.rd32(Vn + 0x1dc) == o.flags() && c.rd32(Vn + 0x244) == o.noiseState() && (int)(int8_t)c.rd8(Vn + 0x248) == o.noiseHold()
           && (int)c.rd32(Vn + 0x1e8) == o.hqFalling() && (int)c.rd32(Vn + 0x278) == o.fbWrite();
    for (const Field& f : floats(o)) if (!same(f32(Vn + f.off), f.v)) {
        if (ok && tb_ < 8) std::printf("  osc %d +0x%x: fw %.9g port %.9g\n", n + 1, f.off, f32(Vn + f.off), f.v);
        ok = false;
    }
    return ok;
}

bool XtAnalogCheck::toneLines() {   // the eighteen flags, and each FEEDBACK voice's line
    for (int i = 0; i < XtAnalogShared::kLines; ++i)
        if (c.rd8(kFbFlags + (uint32_t)i) != shared.lineUsed[i]) return false;
    for (const XtAnalogOsc& o : to) {
        const int sl = o.fbSlotIndex();
        if (sl < 0) continue;
        const uint32_t base = kFbLines + (uint32_t)XtAnalogShared::kLineLen * (uint32_t)sl;
        for (int i = 0; i < XtAnalogShared::kLineLen; ++i)
            if ((int8_t)c.rd8(base + (uint32_t)i) != shared.line[sl][i]) return false;
    }
    return true;
}

void XtAnalogCheck::modInput(const XtModParams& p) {
    c.write(MI, z.data(), 0x10);
    c.wr8(MI + 6, p.on ? 1 : 0); c.wr8(MI + 7, (uint8_t)p.type);
    c.wr8(MI + 8, (uint8_t)p.level); c.wr8(MI + 9, (uint8_t)p.attack); c.wr8(MI + 0xa, (uint8_t)p.release);
}

XtModParams XtAnalogCheck::modParams(int type) {
    XtModParams p;
    p.on = rnd() % 8 != 0;
    p.type = type;
    p.level = rnd() % 4 == 0 ? (rnd() % 2 ? 127 : 0) : (int)(rnd() % 128);
    p.attack = (int)(rnd() % 128); p.release = (int)(rnd() % 128);
    return p;
}

bool XtAnalogCheck::modBlockSame(uint32_t B, const XtModBlock& b) {
    return c.rd32(B) == b.type && same(f32(B + 4), b.a) && same(f32(B + 8), b.b) && same(f32(B + 0xc), b.c);
}

// the input, into the firmware's block and the port's, each holding what it held
bool XtAnalogCheck::modConvert(const XtModParams& p, uint32_t B, XtModBlock& b) {
    modInput(p);
    if (rnd() % 8 == 0) {                    // what the converter may leave there: anything
        b.b = frnd(-1, 2);
        wf(B + 8, b.b);
        if (modForceC) { b.c = frnd(-1, 2); wf(B + 0xc, b.c); }
    }
    xtModBlock(p, b);
    return c.call(0x894e0920, { MI, B }, sp);
}

void XtAnalogCheck::drawAttacks(bool (&atk)[2]) {
    const uint32_t ampEnv[2] = { 4, 8 };
    for (int n = 0; n < 2; ++n) {
        atk[n] = rnd() & 1;
        wf(envAt(ampEnv[n]) + 0x1c, atk[n] ? 25.0f : 0.0f); wf(envAt(ampEnv[n]) + 0x2c, 0.0f);
    }
}

bool XtAnalogCheck::modSame(uint32_t O, const XtMod& m) {
    bool ok = c.rd32(O) == m.type() && c.rd32(O + 0x38) == m.stereoCode() && (uint32_t)c.rd8(O + 0x34) == (m.type() & 0xff);
    for (int i = 0; i < 3; ++i) ok = ok && same(f32(O + 4 + 4 * (uint32_t)i), m.target(i)) && same(f32(O + 0x18 + 4 * (uint32_t)i), m.current(i));
    return ok && same(f32(O + 0x28), m.env()) && same(f32(O + 0x2c), m.lastLevel()) && (c.rd32(O + 0x40) != 0) == m.syncOn() && c.rd32(O + 0x44) == m.mask();
}

bool XtAnalogCheck::modLinesSame(int tone) {   // the tone's two lines
    const uint32_t L = kFmL + 1984 * (uint32_t)tone, R = kFmR + 1984 * (uint32_t)tone;
    const float* a = modPool->line + tone * XtModShared::kLine;
    const float* b = modPool->line + (XtModShared::kTones + tone) * XtModShared::kLine;
    for (uint32_t i = 0; i < XtModShared::kLine; ++i)
        if (!same(f32(L + 4 * i), a[i]) || !same(f32(R + 4 * i), b[i])) return false;
    return true;
}

int XtAnalogCheck::osc2Converter() {
    // OSC 2.  The converter with the input's +2 set, every waveform and the sub
    // oscillator; then both voices in a tone object: the binding (0x894f7070),
    // the voice setup and note-on (0x894f21c0), the install (0x894f2010), the MOD
    // with its Switch off (0x894e0920, 0x894f1b00, 0x894f1d90), the updates
    // (0x894f2090, OSC 1 then 2) and the tone's render (0x894f6d40), with the COSM
    // sections and the TVA stubbed.  Compared every block: both voices' fields,
    // their buffers and masks, the mix, and the shared delay lines.
    cn = cb = 0;
    oscIdx = 1;
    if (!converterCases(200000, -1)) return 1;
    if (!converterCases(100000, -2)) return 1;
    if (!converterCases(100000, 11)) return 1;
    if (!converterCases(100000, 12)) return 1;
    oscIdx = 0;
    std::printf("osc 2 converter: %ld cases, %ld different\n", cn, cb);
    bad += cb;
    return 0;
}

int XtAnalogCheck::toneRig() {
    c.hook(0x894f5570, [](Sh4& m) { m.ret(0); });                 // the TVA
    c.hook(STUB, [](Sh4& m) { m.ret(0); });                       // the COSM sections
    c.hook(0x894f6d78, [&](Sh4& m) { mask2 = m.r[0]; m.r[6] = m.r[0]; m.pc += 2; });       // mov r0,r6: OSC 2's mask
    c.hook(0x894f6da8, [&](Sh4& m) { mask1 = m.r[0]; m.r[9] += 8; m.pc += 2; });           // add #8,r9: after OSC 1
    // a fresh tone: the firmware's voices hold what the port's start with
    c.write(TN, std::vector<uint8_t>(0x2400, 0).data(), 0x2400);
    for (int n = 0; n < 2; ++n) {
        for (const Field& f : floats(to[n])) wf(tv[n] + f.off, f.v);
        c.wr8(tv[n] + 0x248, (uint8_t)to[n].noiseHold());
    }
    c.wr32(TN + 0x14d0, STUB); c.wr32(TN + 0x1634, STUB);
    return 0;
}

int XtAnalogCheck::tones() {
    for (int g = 0; g < nTone; ++g)
        if (!toneCase(g)) return 1;
    return 0;
}
#endif
