// xt_osc's check of the portamento and the keys (XtOscCheck.h; out of XtOsc.cpp in v673): the portamento's
// settings and the pitch ramp; then, after the tuning's parts, the key state, the legato ramp and the key-follow key.
#ifdef XT_OSC_MAIN
#include "XtOscCheck.h"
#include "XtOsc.h"
#include "XtEnvelope.h"
#include "XtKeys.h"
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtoscrig;

// A pitch ramp made at RO by the firmware's constructor (0x894f4860, type 0): false, and why said, if it can't run
bool XtOscCheck::newRamp() {
    const std::vector<uint8_t> z(0x60, 0);
    c.write(RO, z.data(), z.size());
    return xtCheckCall(c, 0x894f4860, { RO, 0 }, sp, "ramp ctor");
}

// The legato ramp's random settings, written at RS for the firmware, and its random cents
XtPortaSettings XtOscCheck::settings() {
    const XtPortaSettings st = xtPortaSettings(rnd() % 4 != 0, (int)(rnd() & 1), (int)(rnd() % 128), (int)(rnd() % 127) - 63, (int)(rnd() % 128));
    const std::vector<uint8_t> z(0x20, 0);
    c.write(RS, z.data(), 0x20);
    c.wr32(RS, st.on ? 1 : 0); wf(RS + 12, st.timeMs); c.wr32(RS + 16, (uint32_t)st.type);
    return st;
}
float XtOscCheck::cents() {
    return rnd() % 7 == 0 ? 0.0f : (float)((int)(rnd() % 12001) - 6000) * (rnd() % 3 == 0 ? 1.0f : 0.1f);
}

int XtOscCheck::portaSettings() {
    // Portamento: the settings converter (0x894e66e0; its matrix fetch
    // 0x894d9750 gives 0) over Time × Time Velo Sens × velocity × type ×
    // switch, and the pitch ramp (constructor 0x894f4860 type 0, start
    // 0x894f4890, tick 0x894f4b00, value 0x894f4c00) over random glides,
    // restarted mid-way too.
    c.hook(0x894d9750, [](Sh4& m) { m.ret(0); });
    long ob = 0, on_ = 0;
    const uint32_t PC = ram + 0x20000, PO = ram + 0x20100;
    for (int sw = 0; sw < 2; ++sw)
        for (int ty = 0; ty < 2; ++ty)
            for (int tm = 0; tm < 128; ++tm)
                for (int sens = -63; sens <= 63; ++sens)
                    for (int vel = (tm + sens + 64) % 5; vel < 128; vel += 5) {
                        std::vector<uint8_t> z(0x40, 0);
                        c.write(PC, z.data(), z.size()); c.write(PO, z.data(), z.size());
                        c.wr8(PC + 2, (uint8_t)vel); c.wr8(PC + 6, (uint8_t)sw); c.wr8(PC + 7, (uint8_t)ty);
                        c.wr8(PC + 8, (uint8_t)tm); c.wr16(PC + 10, (uint16_t)(int16_t)sens);
                        if (!c.call(0x894e66e0, { PC, PO }, sp)) { std::fprintf(stderr, "porta settings: %s\n", c.error().c_str()); return 1; }
                        const XtPortaSettings st = xtPortaSettings(sw != 0, ty, tm, sens, vel);
                        ++on_;
                        const bool same = c.rd32(PO) == (uint32_t)st.on && c.rd32(PO + 4) == 0 && c.rd32(PO + 8) == 0
                                       && c.rd32(PO + 16) == (uint32_t)st.type && bitsEq(f32(PO + 12), st.timeMs);
                        if (!same && ob++ < 5)
                            std::printf("  porta settings sw %d type %d time %d sens %d vel %d: fw %u/%u %g, port %d/%d %g\n", sw, ty, tm, sens, vel,
                                        c.rd32(PO), c.rd32(PO + 16), f32(PO + 12), (int)st.on, st.type, st.timeMs);
                    }
    std::printf("portamento settings: %ld cases, %ld different\n", on_, ob);
    return counted(ob);
}

int XtOscCheck::pitchRamp() {
    long rb = 0, rn = 0;
    for (int g = 0; g < 4000; ++g) {
        std::vector<uint8_t> z(0x60, 0);
        if (!newRamp()) return 1;
        XtPitchRamp port;
        for (int seg = 0; seg < 2; ++seg) {   // a glide, then a new one mid-way
            const float from = (float)((int)(rnd() % 12001) - 6000) * (rnd() % 3 == 0 ? 1.0f : 0.1f);
            const float to = rnd() % 7 == 0 ? from : (float)((int)(rnd() % 12001) - 6000) * 0.1f;
            const XtPortaSettings st = xtPortaSettings(rnd() % 5 != 0, (int)(rnd() & 1), (int)(rnd() % 128), (int)(rnd() % 127) - 63, (int)(rnd() % 128));
            c.write(RS, z.data(), 0x20);
            c.wr32(RS, st.on ? 1 : 0); wf(RS + 12, st.timeMs); c.wr32(RS + 16, (uint32_t)st.type);
            wf(0, 0.0f);
            uint32_t ub; std::memcpy(&ub, &from, 4); c.fb[0][4] = ub; std::memcpy(&ub, &to, 4); c.fb[0][5] = ub;
            if (!c.call(0x894f4890, { RO, RS }, sp)) { std::fprintf(stderr, "ramp start: %s\n", c.error().c_str()); return 1; }
            port.start(from, to, st);
            const int ticks = seg == 0 ? (int)(rnd() % 40) : 1200;
            for (int k = 0; k <= ticks; ++k) {
                if (k > 0) {
                    if (!c.call(0x894f4b00, { RO, 1 }, sp)) { std::fprintf(stderr, "ramp tick: %s\n", c.error().c_str()); return 1; }
                    port.tick(1);
                }
                if (!c.call(0x894f4c00, { RO }, sp)) { std::fprintf(stderr, "ramp value: %s\n", c.error().c_str()); return 1; }
                float fw; std::memcpy(&fw, &c.fb[0][0], 4);
                ++rn;
                if (!bitsEq(fw, port.value()) && rb++ < 6)
                    std::printf("  ramp %d.%d tick %d (from %g to %g, on %d type %d time %g): fw %.9g port %.9g\n", g, seg, k, from, to, (int)st.on,
                                st.type, st.timeMs, fw, port.value());
            }
        }
    }
    std::printf("pitch ramp: %ld values, %ld different\n", rn, rb);
    return counted(rb);
}

int XtOscCheck::keyState() {
    // Mono/Poly: the channel's key state (reset 0x894d6420, note-on
    // 0x894d6330 with the system clock 0x89301940 hooked to the case's ms,
    // note-off 0x894d63c0 over keys 0…127) through random note sequences,
    // every field compared after each event; the ramp's legato update and
    // restart (0x894f48b0, 0x894f4920) mixed with starts and ticks; and the
    // key-follow key (0x894e12c0).
    c.hook(0x89301940, [&](Sh4& m) { m.ret((uint32_t)nowMs); });
    long kb = 0, kn = 0;
    const uint32_t KS = ram + 0x32000, KC = ram + 0x32100;
    for (int seq = 0; seq < 400; ++seq) {
        std::vector<uint8_t> z(0x100, 0);
        c.write(KS, z.data(), 0x24); c.write(KC, z.data(), 0x40);
        c.wr32(KS, KC);
        if (!c.call(0x894d6420, { KS }, sp)) { std::fprintf(stderr, "key reset: %s\n", c.error().c_str()); return 1; }
        XtKeyState ks;
        nowMs = (int32_t)(rnd() % 100000);
        const int span = 1 + (int)(rnd() % 3) * 20;                  // a few keys, or many
        for (int e = 0; e < 300; ++e) {
            const int r3 = (int)(rnd() % 4);
            nowMs += r3 == 0 ? (int32_t)(rnd() % 6) : r3 == 1 ? (int32_t)(rnd() % 60) : (int32_t)(rnd() % 3000);
            const int key = 40 + (int)(rnd() % (uint32_t)span);
            const bool isOn = !(ks.held[key >> 4] & (1u << (key & 15))) && rnd() % 3 != 0;
            int fr = -1, pr = -1;
            if (isOn) {
                ks.press(key);
                c.wr16(KC + 0xc + 2 * (uint32_t)(key >> 4), ks.held[key >> 4]);
                c.wr8(KC + 7, (uint8_t)key);
                if (!c.call(0x894d6330, { KS }, sp)) { std::fprintf(stderr, "key on: %s\n", c.error().c_str()); return 1; }
                ks.noteOn(key, nowMs);
            } else {
                ks.release(key);
                c.wr16(KC + 0xc + 2 * (uint32_t)(key >> 4), ks.held[key >> 4]);
                c.wr8(KC + 9, (uint8_t)key);
                uint32_t r0 = 0;
                if (!c.call(0x894d63c0, { KS, 0, 0x7f }, sp, &r0)) { std::fprintf(stderr, "key off: %s\n", c.error().c_str()); return 1; }
                fr = (int32_t)r0;
                pr = ks.noteOff(key);
            }
            ++kn;
            const bool same = fr == pr && (int8_t)c.rd8(KS + 0xc) == (int8_t)ks.cur && (int32_t)c.rd32(KS + 0x10) == ks.lastMs
                && c.rd8(KS + 0x14) == ks.window && c.rd8(KS + 0x1a) == ks.prevPoly && (c.rd8(KS + 0x1b) != 0) == ks.prevPolyHeld
                && c.rd8(KS + 0x1c) == ks.lastPoly && (c.rd8(KS + 0x1d) != 0) == ks.lastPolyHeld && c.rd8(KS + 0x20) == ks.prevMono
                && (c.rd8(KS + 0x21) != 0) == ks.prevMonoHeld && c.rd8(KS + 0x22) == ks.lastMono && (c.rd8(KS + 0x23) != 0) == ks.lastMonoHeld;
            if (!same && kb++ < 5)
                std::printf("  key state seq %d event %d (%s %d at %d ms): fw r %d cur %d win %d poly %d/%d %d/%d mono %d/%d %d/%d; port r %d cur %d win %d"
                            " poly %d/%d %d/%d mono %d/%d %d/%d\n", seq, e, isOn ? "on" : "off", key, nowMs, fr, (int8_t)c.rd8(KS + 0xc),
                            c.rd8(KS + 0x14), c.rd8(KS + 0x1a), c.rd8(KS + 0x1b), c.rd8(KS + 0x1c), c.rd8(KS + 0x1d), c.rd8(KS + 0x20),
                            c.rd8(KS + 0x21), c.rd8(KS + 0x22), c.rd8(KS + 0x23), pr, ks.cur, ks.window, ks.prevPoly, (int)ks.prevPolyHeld,
                            ks.lastPoly, (int)ks.lastPolyHeld, ks.prevMono, (int)ks.prevMonoHeld, ks.lastMono, (int)ks.lastMonoHeld);
        }
    }
    std::printf("key state: %ld events, %ld different\n", kn, kb);
    return counted(kb);
}

int XtOscCheck::legatoRamp() {
    long lb2 = 0, lgn = 0;
    for (int g = 0; g < 4000; ++g) {
        if (!newRamp()) return 1;
        XtPitchRamp port;
        for (int op = 0; op < 60; ++op) {
            const int what = op == 0 ? 0 : (int)(rnd() % 8);
            if (what == 0 || what == 1) {                            // a note-on start
                const float from = cents(), to = cents();
                const XtPortaSettings st = settings();
                uint32_t ub; std::memcpy(&ub, &from, 4); c.fb[0][4] = ub; std::memcpy(&ub, &to, 4); c.fb[0][5] = ub;
                if (!c.call(0x894f4890, { RO, RS }, sp)) { std::fprintf(stderr, "ramp start: %s\n", c.error().c_str()); return 1; }
                port.start(from, to, st);
            } else if (what == 2 || what == 3) {                     // a legato note: new settings, then a restart or not
                const XtPortaSettings st = settings();
                if (!c.call(0x894f48b0, { RO, RS }, sp)) { std::fprintf(stderr, "ramp update: %s\n", c.error().c_str()); return 1; }
                port.update(st);
                if (what == 2) {
                    const float from = cents(), to = cents();
                    uint32_t ub; std::memcpy(&ub, &from, 4); c.fb[0][4] = ub; std::memcpy(&ub, &to, 4); c.fb[0][5] = ub;
                    if (!c.call(0x894f4920, { RO }, sp)) { std::fprintf(stderr, "ramp restart: %s\n", c.error().c_str()); return 1; }
                    port.restart(from, to);
                }
            } else {
                const int n = (int)(rnd() % 30);
                for (int k = 0; k < n; ++k) {
                    if (!c.call(0x894f4b00, { RO, 1 }, sp)) { std::fprintf(stderr, "ramp tick: %s\n", c.error().c_str()); return 1; }
                    port.tick(1);
                    if (!c.call(0x894f4c00, { RO }, sp)) { std::fprintf(stderr, "ramp value: %s\n", c.error().c_str()); return 1; }
                    float fw; std::memcpy(&fw, &c.fb[0][0], 4);
                    ++lgn;
                    if (!bitsEq(fw, port.value()) && lb2++ < 6)
                        std::printf("  legato ramp %d op %d tick %d: fw %.9g port %.9g\n", g, op, k, fw, port.value());
                }
            }
            if (!c.call(0x894f4c00, { RO }, sp)) { std::fprintf(stderr, "ramp value: %s\n", c.error().c_str()); return 1; }
            float fw; std::memcpy(&fw, &c.fb[0][0], 4);
            ++lgn;
            if (!bitsEq(fw, port.value()) && lb2++ < 6) std::printf("  legato ramp %d op %d (%d): fw %.9g port %.9g\n", g, op, what, fw, port.value());
        }
    }
    std::printf("legato ramp: %ld values, %ld different\n", lgn, lb2);
    return counted(lb2);
}

int XtOscCheck::keyFollowKey() {
    long fb2 = 0, fn = 0;
    for (int kf = -2000; kf <= 2000; kf += 10)
        for (int co = -60; co <= 60; co += (kf % 100 == 0 ? 1 : 7))
            for (int key = 0; key < 128; ++key) {
                uint32_t r0 = 0;
                if (!c.call(0x894e12c0, { (uint32_t)key, (uint32_t)(int32_t)co, (uint32_t)(int32_t)kf, 60 }, sp, &r0)) {
                    std::fprintf(stderr, "key-follow key: %s\n", c.error().c_str()); return 1;
                }
                ++fn;
                if ((int)(r0 & 0xff) != xtKeyFollowKey(key, co, kf) && fb2++ < 5)
                    std::printf("  key-follow key %d coarse %d kf %d: fw %u port %d\n", key, co, kf, r0 & 0xff, xtKeyFollowKey(key, co, kf));
            }
    std::printf("key-follow key: %ld cases, %ld different\n", fn, fb2);
    return counted(fb2);
}
#endif
