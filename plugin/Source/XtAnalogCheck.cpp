// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): main, what every pass runs on, and the converter's cases.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <memory>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

// The cases the command line gives (none: 3000) and the switches; the passes' notes, as main took them of nCases
bool XtAnalogCheck::cases(const char* text) {
    if (text != nullptr && !xtCheckInt(text, nPcm)) return false;
    pcmOnly = xtSwitch("XT_ANALOG_ONLY") != nullptr;
    seed = (uint32_t)xtSwitchInt("XT_ANALOG_SEED", 12345);
    nCases = pcmOnly ? 0 : nPcm;
    nHq = nLa = nSs = nSub = nCases * 2 / 7;
    nCal = nLa * 2;
    nSubAll = nSub * (kWaves - kSub);
    nSubCal = nSub * 2;
    nMix = nSub * 4;
    nTone = nCases;
    return true;
}

// The system's update, after a change of the calibration's parameters: false, and why said, if it can't run
bool XtAnalogCheck::systemUpdate() {
    return xtCheckCall(c, 0x894e5f80, { 0x89d1b070u, 0, 0, 0 }, sp, "system");
}

float XtAnalogCheck::velFactor(int vel, int curve, int sens) {
    return div(flt(xtVelCurveValue(vel, xtVelSens(sens), xtVelCurve(curve))), 32768.0f);
}

XtAnalogCheck::Case XtAnalogCheck::newCase(bool wide) {
    Case k;
    k.p.wave = (int)(rnd() % 11);
    k.p.impact = (int)(rnd() % 41);
    k.p.pw = (int)(rnd() % 127) - 63; k.p.pwKf = (int)(rnd() % 41) - 20; k.p.pwLfo = (int)(rnd() % 127) - 63; k.p.pwEnv = (int)(rnd() % 127) - 63;
    k.p.fat = (int)(rnd() % 128); k.p.fatKf = (int)(rnd() % 41) - 20; k.p.fatLfo = (int)(rnd() % 127) - 63; k.p.fatEnv = (int)(rnd() % 127) - 63;
    if (rnd() % 4 == 0) k.p.pwKf = k.p.fatKf = 0;
    k.key = (int)(rnd() % 128); k.key2 = (int)(rnd() % 128); k.vel = 1 + (int)(rnd() % 127);
    k.coarse = (int)(rnd() % 97) - 48; k.kf = (rnd() & 1) ? 1000 : (int)(rnd() % 4001) - 2000; k.fine = (int)(rnd() % 1001) - 500;
    if (!wide) k.coarse = (int)(rnd() % 25) - 12;
    k.gainDb = (int)(rnd() % 25) - 12; k.level = (int)(rnd() % 128); k.levelKf = (int)(rnd() % 41) * 10 - 200;
    k.fatCurve = (int)(rnd() % 8); k.fatSens = (int)(rnd() % 127) - 63; k.pwCurve = (int)(rnd() % 8); k.pwSens = (int)(rnd() % 127) - 63;
    return k;
}

void XtAnalogCheck::writeInput(const Case& k) {
    c.write(P, z.data(), 0x100); c.write(part, z.data(), 0x200);
    c.wr8(P + 2, (uint8_t)oscIdx);
    c.wr8(P + 3, (uint8_t)k.key); c.wr8(P + 4, (uint8_t)k.vel); c.wr8(P + 0xa, (uint8_t)(int8_t)k.gainDb);
    c.wr16(P + 0xe, (uint16_t)(int16_t)k.kf); c.wr16(P + 0x68, (uint16_t)(int16_t)k.coarse); c.wr32(P + 0x70, (uint32_t)(int32_t)k.fine);
    c.wr8(P + 0x7c, (uint8_t)k.key2);
    c.wr8(P + 0x1c, (uint8_t)k.level); c.wr16(P + 0x1e, (uint16_t)(int16_t)k.levelKf);
    c.wr8(P + 0x21, (uint8_t)xtVelCurve(1)); c.wr16(P + 0x22, (uint16_t)(int16_t)xtVelSens(0));
    c.wr8(P + 0x24, (uint8_t)k.p.wave); c.wr8(P + 0x25, (uint8_t)k.p.impact); c.wr8(P + 0x26, (uint8_t)(int8_t)k.p.pw);
    c.wr16(P + 0x28, (uint16_t)(int16_t)(k.p.pwKf * 10)); c.wr8(P + 0x2a, (uint8_t)(int8_t)k.p.pwLfo); c.wr8(P + 0x2b, (uint8_t)(int8_t)k.p.pwEnv);
    c.wr8(P + 0x2c, (uint8_t)xtVelCurve(k.pwCurve)); c.wr16(P + 0x2e, (uint16_t)(int16_t)xtVelSens(k.pwSens));
    c.wr8(P + 0x30, (uint8_t)k.p.fat); c.wr16(P + 0x32, (uint16_t)(int16_t)(k.p.fatKf * 10));
    c.wr8(P + 0x34, (uint8_t)(int8_t)k.p.fatLfo); c.wr8(P + 0x35, (uint8_t)(int8_t)k.p.fatEnv);
    c.wr8(P + 0x36, (uint8_t)xtVelCurve(k.fatCurve)); c.wr16(P + 0x38, (uint16_t)(int16_t)xtVelSens(k.fatSens));
    c.wr8(P + 0x3a, (uint8_t)(int8_t)k.p.detune); c.wr8(P + 0x3b, (uint8_t)k.p.subOctave); c.wr8(P + 0x3c, (uint8_t)k.p.subLevel);
    c.wr32(P + 0xdc, part);
}

XtAnalogBlock XtAnalogCheck::portBlock(const Case& k) {
    XtAnalogParams q = k.p;
    q.pw += mtx; q.pwLfo += mtx; q.pwEnv += mtx; q.fat += mtx; q.fatLfo += mtx; q.fatEnv += mtx; q.detune += mtx;
    return xtAnalogBlock(q, k.key, xtPitch10(k.key, k.coarse, k.kf, k.fine), k.gainDb, velFactor(k.vel, k.fatCurve, k.fatSens),
                         velFactor(k.vel, k.pwCurve, k.pwSens), oscIdx != 0);
}

// The converter
bool XtAnalogCheck::converterCases(int n, int wave) {
    if (pcmOnly) return true;
    for (int g = 0; g < n; ++g) {
        Case k = newCase(true);
        if (wave >= 0) { k.p.wave = wave; k.p.detune = (int)(rnd() % 127) - 63; }
        if (wave == -2) {                       // the sub oscillator: Sub Octave, Level and Detune; every depth's segment
            k.p.subOctave = (int)(rnd() % 4); k.p.subLevel = (int)(rnd() % 128); k.p.detune = (int)(rnd() % 127) - 63;
        }
        mtx = (g % 3 == 0) ? (int)(rnd() % 75) - 37 : 0;
        writeInput(k);
        c.write(OUT, z.data(), 0x100);
        if (!c.call(0x894e1920, { P, OUT }, sp)) { std::fprintf(stderr, "converter: %s\n", c.error().c_str()); return false; }
        const XtAnalogBlock b = portBlock(k);
        ++cn;
        const float fw[14] = { f32(OUT + 0x84), f32(OUT + 0x88), f32(OUT + 0x90), f32(OUT + 0x98), f32(OUT + 0x9c), f32(OUT + 0xa0),
                               f32(OUT + 0xac), f32(OUT + 0xb0), f32(OUT + 0x5c), f32(OUT + 8), f32(OUT + 0xbc), f32(OUT + 0xc0),
                               f32(OUT + 0xb4), f32(OUT + 0xb8) };
        const float po[14] = { b.fat, b.fatEnv, b.fatLfo, b.pw, b.pwEnv, b.pwLfo, b.impact, b.slope, b.gain,
                               xtPitchCents(k.key, k.coarse, k.kf, k.fine, 69, false), b.tone, b.toneKf, b.subOn, b.subLevel };
        static const char* name[14] = { "fat", "fat env", "fat lfo", "pw", "pw env", "pw lfo", "impact", "slope", "gain", "cents", "tone", "tone kf", "sub on", "sub level" };
        // the envelopes (pitch, amp, Fat, PW) and LFOs the binding (0x894f7070) takes: OSC 1's 1…4 and LFO 1, OSC 2's 5…8 and LFO 2
        const uint32_t e0 = oscIdx ? 4 : 0, l0 = oscIdx ? 2 : 1;
        bool ok = (int)c.rd32(OUT + 0x80) == b.code && c.rd32(OUT + 0x8c) == e0 + 3 && c.rd32(OUT + 0x94) == l0
                  && c.rd32(OUT + 0xa4) == e0 + 2 && c.rd32(OUT + 0xa8) == l0 && c.rd32(OUT + 0x20) == e0 + 1 && c.rd32(OUT + 0x38) == l0
                  && c.rd32(OUT + 0x4c) == e0 + 4 && c.rd32(OUT + 0x50) == l0;
        for (int i = 0; i < 14; ++i) ok = ok && same(fw[i], po[i]);
        if (!ok && cb++ < 8) {
            std::printf("  converter wave %d key %d mtx %d pw %d kf %d fat %d kf %d: code %u/%d", k.p.wave, k.key, mtx, k.p.pw, k.p.pwKf, k.p.fat,
                        k.p.fatKf, c.rd32(OUT + 0x80), b.code);
            for (int i = 0; i < 14; ++i)
                if (!same(fw[i], po[i])) std::printf(" %s %.9g/%.9g", name[i], fw[i], po[i]);
            std::printf("\n");
        }
    }
    return true;
}

int XtAnalogCheck::open() {
    {
        std::vector<float> v;
        if (!xtFwOscWaveGains(v)) { std::fprintf(stderr, "wave gains failed\n"); return 1; }
        xtOscSetWaveGains(v.data());
    }
    // one-off: the check's own set-up, as main had it: the calibration and the hooks its passes run on
    if (!c.loadRom(argv[1])) return 1;
    c.mapRam(ram, 0x100000);
    c.hook(0x894796d0, [](Sh4& m) { m.ret(0); });
    c.hook(0x8947d310, [](Sh4& m) {
        const int id = (int16_t)m.r[5];
        m.ret((uint32_t)xtAnalogSys(id));
    });
    if (!c.call(0x894e5f80, { 0x89d1b070u, 0, 0, 0 }, sp)) { std::fprintf(stderr, "system: %s\n", c.error().c_str()); return 1; }
    c.hook(0x894d96d0, [&](Sh4& m) { m.ret((uint32_t)mtx); });
    for (uint32_t a : { 0x894e7010u, 0x894e70b0u, 0x894e7320u, 0x894e7520u }) c.hook(a, [&](Sh4& m) { m.ret(zero); });
    return 0;
}

int XtAnalogCheck::converter() {
    if (!converterCases(200000, -1)) return 1;
    std::printf("converter: %ld cases, %ld different\n", cn, cb);
    return 0;
}

int main(int argc, char** argv) {
    if (argc < 2 || !xtAnalogLoadTables(argv[1]) || !xtOscLoadTables(argv[1]) || !xtCosmLoadTables(argv[1]) || !xtFwOpen(argv[1])) {
        std::fprintf(stderr, "usage: xt_analog rom.2.bin [cases]\n");
        return 2;
    }
    xtf::flushDenormals();   // XtFloat.h: as the SH-4 does, and the plugin's audio thread
    const auto check = std::make_unique<XtAnalogCheck>();
    check->argv = argv;
    if (!check->cases(argc > 2 ? argv[2] : nullptr)) {
        std::fprintf(stderr, "xt_analog: cases is not a number: %s\n", argv[2]);
        return 2;
    }
    for (const auto run : kXtAnalogParts) {
        if (const int failed = ((*check).*run)()) return failed;
    }
    return check->bad ? 3 : 0;
}
#endif
