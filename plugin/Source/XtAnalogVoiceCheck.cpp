// xt_analog's check (XtAnalogCheck.h; out of XtAnalog.cpp in v676): one voice: its rig and compares, and the passes over the waveforms.
#ifdef XT_ANALOG_MAIN
#include "XtAnalogCheck.h"
#include "XtEnvelope.h"
#include "XtOsc.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace xtf;

// the eighteen flags and the voice's whole delay line
bool XtAnalogCheck::linesSame() {
    for (int i = 0; i < XtAnalogShared::kLines; ++i)
        if (c.rd8(kFbFlags + (uint32_t)i) != shared.lineUsed[i]) return false;
    const int sl = osc.fbSlotIndex();
    if (sl < 0) return true;
    const uint32_t base = kFbLines + (uint32_t)XtAnalogShared::kLineLen * (uint32_t)sl;
    for (int i = 0; i < XtAnalogShared::kLineLen; ++i)
        if ((int8_t)c.rd8(base + (uint32_t)i) != shared.line[sl][i]) return false;
    return true;
}

bool XtAnalogCheck::stateSame(bool full) {
    bool ok = same(f32(V + 0x144), osc.ratio()) && same(f32(V + 0x154), osc.gainTarget()) && same(f32(V + 0x1c0), osc.fatTarget())
           && same(f32(V + 0x1c8), osc.pwTarget());
    if (code == 3) ok = ok && same(f32(V + 0x1e0), osc.edge());
    if (code == 8) ok = ok && (int)(int8_t)c.rd8(V + 0x248) == osc.noiseHold();
    if (code == 9 || code == 10) {
        ok = ok && same(f32(V + 0x1f4), osc.laStep()) && same(f32(V + 0x224), osc.laSteepTarget()) && c.rd32(V + 0x20c) == 0;
        if (full) ok = ok && same(f32(V + 0x228), osc.laSteep()) && same(f32(V + 0x218), osc.laPhase2());
    }
    if (code == 12) {
        ok = ok && same(f32(V + 0x24c), osc.detuneTarget()) && same(f32(V + 0x254), osc.mixTarget());
        if (full)
            ok = ok && same(f32(V + 0x250), osc.detune()) && same(f32(V + 0x258), osc.mix()) && same(f32(V + 0x274), osc.fbState())
                 && (int)c.rd32(V + 0x278) == osc.fbWrite() && (int)c.rd32(V + 0x27c) == osc.fbSlotIndex();
    }
    if (code == 11) {
        ok = ok && same(f32(V + 0x24c), osc.detuneTarget()) && same(f32(V + 0x254), osc.mixTarget()) && same(f32(kSsCount), shared.superSaw);
        if (full) {
            ok = ok && same(f32(V + 0x250), osc.detune()) && same(f32(V + 0x258), osc.mix());
            for (int i = 0; i < 6; ++i) ok = ok && same(f32(V + 0x25c + 4 * (uint32_t)i), osc.sidePhase(i));
        }
    }
    if (allFields) {                           // every field the sub oscillator's code touches or reads, whatever the waveform
        ok = ok && same(f32(V + 0x1e0), osc.edge()) && (int)(int8_t)c.rd8(V + 0x248) == osc.noiseHold() && same(f32(V + 0x1ec), osc.subPwTarget())
             && same(f32(V + 0x1f4), osc.laStep()) && same(f32(V + 0x1f8), osc.subStep()) && same(f32(V + 0x200), osc.subLevelTarget())
             && same(f32(V + 0x208), osc.rampEnd()) && same(f32(V + 0x210), osc.rampEnd2()) && same(f32(V + 0x224), osc.laSteepTarget())
             && same(f32(V + 0x22c), osc.laSteep2Target()) && same(f32(V + 0x234), osc.steepTarget()) && same(f32(V + 0x23c), osc.steep2Target());
        if (full)
            ok = ok && same(f32(V + 0x1f0), osc.subPw()) && same(f32(V + 0x1fc), osc.subPhase()) && same(f32(V + 0x204), osc.subLevel())
                 && same(f32(V + 0x218), osc.laPhase2()) && same(f32(V + 0x21c), osc.laPhase3()) && same(f32(V + 0x228), osc.laSteep())
                 && same(f32(V + 0x230), osc.laSteep2()) && same(f32(V + 0x238), osc.steep()) && same(f32(V + 0x240), osc.steep2());
    }
    if (full)
        ok = ok && same(f32(V + 0x158), osc.gain()) && same(f32(V + 0x1c4), osc.fat()) && same(f32(V + 0x1cc), osc.pw())
             && same(f32(V + 0x1d0), osc.decay()) && same(f32(V + 0x1d4), osc.phase()) && same(f32(V + 0x1d8), osc.impact())
             && c.rd32(V + 0x1dc) == osc.flags() && c.rd32(V + 0x244) == osc.noiseState() && same(f32(V + 0x1e4), osc.hqLevel())
             && (int)c.rd32(V + 0x1e8) == osc.hqFalling();
    return ok;
}

void XtAnalogCheck::dump(const char* what, int g, int blk) {
    std::printf("  %s %d.%d code %d: ratio %.9g/%.9g gain %.9g/%.9g cur %.9g/%.9g fat %.9g/%.9g %.9g/%.9g pw %.9g/%.9g %.9g/%.9g dec %.9g/%.9g "
                "phase %.9g/%.9g imp %.9g/%.9g flags %u/%u edge %.9g/%.9g noise %u/%u hold %d/%d hq %.9g/%.9g %d/%d\n", what, g, blk, code, f32(V + 0x144),
                osc.ratio(), f32(V + 0x154), osc.gainTarget(), f32(V + 0x158), osc.gain(), f32(V + 0x1c0), osc.fatTarget(), f32(V + 0x1c4),
                osc.fat(), f32(V + 0x1c8), osc.pwTarget(), f32(V + 0x1cc), osc.pw(), f32(V + 0x1d0), osc.decay(), f32(V + 0x1d4), osc.phase(),
                f32(V + 0x1d8), osc.impact(), c.rd32(V + 0x1dc), osc.flags(), f32(V + 0x1e0), osc.edge(), c.rd32(V + 0x244), osc.noiseState(),
                (int)(int8_t)c.rd8(V + 0x248), osc.noiseHold(), f32(V + 0x1e4), osc.hqLevel(), (int)c.rd32(V + 0x1e8), osc.hqFalling());
    if (code == 11)
        std::printf("    ss: detune %.9g/%.9g %.9g/%.9g mix %.9g/%.9g %.9g/%.9g phases %.9g/%.9g %.9g/%.9g count %.9g/%.9g\n", f32(V + 0x24c), osc.detuneTarget(),
                    f32(V + 0x250), osc.detune(), f32(V + 0x254), osc.mixTarget(), f32(V + 0x258), osc.mix(), f32(V + 0x25c), osc.sidePhase(0), f32(V + 0x270),
                    osc.sidePhase(5), f32(kSsCount), shared.superSaw);
    if (code == 12)
        std::printf("    fb: tap %.9g/%.9g %.9g/%.9g level %.9g/%.9g %.9g/%.9g state %.9g/%.9g w %d/%d line %d/%d\n", f32(V + 0x24c), osc.detuneTarget(),
                    f32(V + 0x250), osc.detune(), f32(V + 0x254), osc.mixTarget(), f32(V + 0x258), osc.mix(), f32(V + 0x274), osc.fbState(),
                    (int)c.rd32(V + 0x278), osc.fbWrite(), (int)c.rd32(V + 0x27c), osc.fbSlotIndex());
    if (allFields)
        std::printf("    sub: pw %.9g/%.9g %.9g/%.9g step %.9g/%.9g %.9g/%.9g phase %.9g/%.9g level %.9g/%.9g %.9g/%.9g ramp %.9g/%.9g %.9g/%.9g\n"
                    "    z %.9g/%.9g %.9g/%.9g q %.9g/%.9g %.9g/%.9g %.9g/%.9g %.9g/%.9g sq %.9g/%.9g %.9g/%.9g %.9g/%.9g %.9g/%.9g\n",
                    f32(V + 0x1ec), osc.subPwTarget(), f32(V + 0x1f0), osc.subPw(), f32(V + 0x1f4), osc.laStep(), f32(V + 0x1f8), osc.subStep(), f32(V + 0x1fc),
                    osc.subPhase(), f32(V + 0x200), osc.subLevelTarget(), f32(V + 0x204), osc.subLevel(), f32(V + 0x208), osc.rampEnd(), f32(V + 0x210), osc.rampEnd2(),
                    f32(V + 0x218), osc.laPhase2(), f32(V + 0x21c), osc.laPhase3(), f32(V + 0x224), osc.laSteepTarget(), f32(V + 0x228), osc.laSteep(), f32(V + 0x22c),
                    osc.laSteep2Target(), f32(V + 0x230), osc.laSteep2(), f32(V + 0x234), osc.steepTarget(), f32(V + 0x238), osc.steep(), f32(V + 0x23c), osc.steep2Target(),
                    f32(V + 0x240), osc.steep2());
    if (code == 9 || code == 10)
        std::printf("    la: step %.9g/%.9g steep %.9g/%.9g %.9g/%.9g z %.9g/%.9g +0x20c %08x\n", f32(V + 0x1f4), osc.laStep(), f32(V + 0x224),
                    osc.laSteepTarget(), f32(V + 0x228), osc.laSteep(), f32(V + 0x218), osc.laPhase2(), c.rd32(V + 0x20c));
}

bool XtAnalogCheck::otherSame() {
    for (size_t i = 0; i < otherWords.size(); ++i)
        if (c.rd32(V + otherWords[i]) != otherAtStart[i]) {
            if (ob++ < 4) std::printf("  word +0x%x was %08x, now %08x\n", otherWords[i], otherAtStart[i], c.rd32(V + otherWords[i]));
            return false;
        }
    return true;
}

void XtAnalogCheck::report(const char* pass, int cases, int w0, int w1) {
    std::printf("%snote-on and update: %ld cases, %ld different\n", pass, nn, nb);
    std::printf("%sinstall: %d cases, %ld routines not as the map\n", pass, cases, wb);
    bad += nb + wb + mb;
    for (int w = w0; w < w1; ++w) {
        std::printf("%s: %ld blocks of 32 frames, %ld different (peak %.4g of 2^31)\n", waveName[w], dn[w], db[w], peak[w] / 2147483648.0f);
        bad += db[w];
        dn[w] = db[w] = 0;
    }
    std::printf("%swrap masks: %ld different\n", pass, mb);
    nn = nb = wb = mb = 0;
}

int XtAnalogCheck::voiceRig() {
    // The voice: the converter's block, the note-on, the install, then blocks
    // of the installed routine with an update every few blocks, the state,
    // the output and the returned mask compared after each.  Each case
    // takes one of the waveforms the port plays, in turn; HQ-SAW and
    // HQ-SQUARE in a second pass, after the others.
    c.write(V, z.data(), 0x1000);
    c.wr32(V + 0x970, EP); c.wr32(V + 0x974, EF); c.wr32(V + 0x978, EW); c.wr32(V + 0x97c, EA);
    for (uint32_t o = 0x980; o < 0x990; o += 4) c.wr32(V + o, LF);
    shared.superSaw = f32(kSsCount);
    for (uint32_t o = 0x144; o < 0x280; o += 4) {
        static const uint32_t held[] = { 0x144, 0x154, 0x158, 0x1bc, 0x1c0, 0x1c4, 0x1c8, 0x1cc, 0x1d0, 0x1d4, 0x1d8, 0x1dc, 0x1e0, 0x1e4, 0x1e8, 0x1ec, 0x1f0, 0x1f4, 0x1f8, 0x1fc,
                                         0x200, 0x204, 0x208, 0x210, 0x218, 0x21c, 0x224, 0x228, 0x22c, 0x230, 0x234, 0x238, 0x23c, 0x240, 0x244, 0x248,
                                         0x24c, 0x250, 0x254, 0x258, 0x25c, 0x260, 0x264, 0x268, 0x26c, 0x270, 0x274, 0x278, 0x27c };
        if (std::find(std::begin(held), std::end(held), o) == std::end(held)) otherWords.push_back(o);
    }
    return 0;
}

int XtAnalogCheck::voices() {
    bad = cb;
    for (int g = 0; g < nCases; ++g)
        if (!voiceCase(g, g % 7)) return 1;
    report("", nCases, 0, 7);
    for (int g = 0; g < nHq; ++g)
        if (!voiceCase(nCases + g, 7 + g % 2)) return 1;
    report("hq ", nHq, 7, 9);
    for (int g = 0; g < nLa; ++g)
        if (!voiceCase(nCases + nHq + g, 9 + g % 2)) return 1;
    report("la ", nLa, 9, 11);
    return 0;
}

// LA-SQUARE and LA-SAW, then with the system's other Tones and Tone KFs
int XtAnalogCheck::laTonesPlain() {
    return laTones("la tones ", nCal, nCases + nHq + nLa, 9);
}

int XtAnalogCheck::superSaw() {
    // SUPER-SAW, its converter case first
    cn = cb = 0;
    if (!converterCases(200000, 11)) return 1;
    std::printf("super-saw converter: %ld cases, %ld different\n", cn, cb);
    bad += cb;
    for (int g = 0; g < nSs; ++g)
        if (!voiceCase(nCases + nHq + nLa + nCal + g, 11)) return 1;
    report("super-saw ", nSs, 11, 12);
    return 0;
}

int XtAnalogCheck::feedback() {
    // FEEDBACK-OSC, its converter case first
    cn = cb = 0;
    if (!converterCases(200000, 12)) return 1;
    std::printf("feedback-osc converter: %ld cases, %ld different\n", cn, cb);
    bad += cb;
    for (int g = 0; g < nSs; ++g)
        if (!voiceCase(nCases + nHq + nLa + nCal + nSs + g, 12)) return 1;
    report("feedback-osc ", nSs, 12, 13);
    return 0;
}

int XtAnalogCheck::subVoices() {
    // The sub oscillator: the converter, then each waveform with it on; the same
    // voice throughout, so what a note leaves on it (+0x208) reaches the next
    cn = cb = 0;
    if (!converterCases(200000, -2)) return 1;
    std::printf("sub converter: %ld cases, %ld different\n", cn, cb);
    bad += cb;
    allFields = true;
    otherAtStart.clear();
    for (uint32_t o : otherWords) otherAtStart.push_back(c.rd32(V + o));
    for (int g = 0; g < nSubAll; ++g)
        if (!voiceCase(nCases + g, kSub + g % (kWaves - kSub))) return 1;
    report("sub ", nSubAll, kSub, kWaves);
    return 0;
}

// LA-SQUARE and LA-SAW with the system's other Tones and Tone KFs
int XtAnalogCheck::laTonesSub() {
    return laTones("sub la tones ", nSubCal, nCases + nSubAll, kSub + 9);
}

int XtAnalogCheck::mixed() {
    for (int g = 0; g < nMix; ++g) {
        const uint32_t w = rnd() % (uint32_t)kWaves;
        if (!voiceCase(nCases + nSubAll + nSubCal + g, (int)w)) return 1;
    }
    report("mixed ", nMix, 0, kWaves);
    std::printf("sub other words of the voice: %ld different\n", ob);
    bad += ob;
    return 0;
}

// LA-SQUARE and LA-SAW on the system's other Tones and Tone KFs, drawn for each note and put back after: n notes,
// numbered from g0, their waveforms from w0 (main's two loops, as one)
int XtAnalogCheck::laTones(const char* pass, int n, int g0, int w0) {
    int saved[4];
    for (int i = 0; i < 4; ++i) saved[i] = xtAnalogSys(kLaSawTone + i);
    for (int g = 0; g < n; ++g) {
        for (const int id : { kLaSawTone, kLaSquTone }) xtAnalogSetSys(id, (int)(rnd() % 128));
        for (const int id : { kLaSawToneKf, kLaSquToneKf }) xtAnalogSetSys(id, (int)(rnd() % 15));
        if (!systemUpdate() || !voiceCase(g0 + g, w0 + g % 2)) return 1;
    }
    for (int i = 0; i < 4; ++i) xtAnalogSetSys(kLaSawTone + i, saved[i]);
    if (!systemUpdate()) return 1;
    report(pass, n, w0, w0 + 2);
    return 0;
}
#endif
