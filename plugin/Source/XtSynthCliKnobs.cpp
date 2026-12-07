// The XtSynth command line's knobs from the environment, by group (XtSynthCli.h; out of XtSynth.cpp in v674, where
// XT_SYNTH_MAIN's settings are listed: XtSynthCli.cpp now).
#ifdef XT_SYNTH_MAIN
#include "XtSynthCli.h"
#include "XtSwitches.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
// An analog OSC's knobs from "wave,impact,pw,pwKf,pwLfo,pwEnv,fat,fatKf,fatLfo,fatEnv[,detune[,subOctave,subLevel]]":
// the KFs given in %, kept in tenths
void analogFromText(const char* e, XtAnalogParams& a) {
    std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &a.wave, &a.impact, &a.pw, &a.pwKf, &a.pwLfo, &a.pwEnv, &a.fat, &a.fatKf, &a.fatLfo,
                &a.fatEnv, &a.detune, &a.subOctave, &a.subLevel);
    a.pwKf /= 10;
    a.fatKf /= 10;
}

// An OSC's Robot Voice, Vari Sw, Start Offset and Playback Mode: `sfx` "" for OSC 1's settings, "2" for OSC 2's
void oscPlayFromSwitches(XtOscControls& o, const std::string& sfx) {
    o.robot = xtSwitchInt(("XT_ROBOT" + sfx).c_str(), 0) != 0;
    o.vari = xtSwitchInt(("XT_VARI" + sfx).c_str(), 1) != 0;
    o.startOffset = xtSwitchInt(("XT_START" + sfx).c_str(), o.startOffset);
    o.playbackMode = std::clamp(xtSwitchInt(("XT_PLAYBACK" + sfx).c_str(), o.playbackMode), 0, 3);
}
} // namespace

int XtSynthCli::oscKnobs(int, char**) {
    if (const char* e = std::getenv("XT_ADSR"))     // amp envelope knobs "a,d,s,r"
        std::sscanf(e, "%d,%d,%d,%d", &c.attack, &c.decay, &c.sustain, &c.release);
    if (const char* e = std::getenv("XT_LFO")) {    // LFO "wave,rate,depth,delay,mode,fade,offset,keysync"
        int ks = 1;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d", &c.lfoWave, &c.lfoRate, &c.lfoPitchDepth, &c.lfoDelay, &c.lfoFadeMode, &c.lfoFade,
                    &c.lfoOffset, &ks);
        c.lfoKeySync = ks != 0;
    }
    if (const char* e = std::getenv("XT_PENV"))     // pitch envelope "a,d,s,r,depth"
        std::sscanf(e, "%d,%d,%d,%d,%d", &c.pAttack, &c.pDecay, &c.pSustain, &c.pRelease, &c.pDepth);
    if (const char* e = std::getenv("XT_TENV"))
        std::sscanf(e, "%d,%d,%d,%d,%d", &c.tAttack, &c.tDecay, &c.tSustain, &c.tRelease, &c.tDepth);
    if (const char* e = std::getenv("XT_FENV"))
        std::sscanf(e, "%d,%d,%d,%d,%d", &c.fAttack, &c.fDecay, &c.fSustain, &c.fRelease, &c.fDepth);
    if (const char* e = std::getenv("XT_OSC"))
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d", &c.oscTime, &c.oscTimeOffset, &c.oscTimeKF, &c.oscFormant, &c.oscFormantKF,
                    &c.energy, &c.lfoTimeDepth, &c.lfoFormantDepth);
    if (const char* e = std::getenv("XT_ANALOG")) {
        c.oscType = 0;
        analogFromText(e, c.ana);
    }
    if (const char* e = std::getenv("XT_ANALOG2")) {
        c.osc2.on = true;
        c.osc2.oscType = 0;
        analogFromText(e, c.osc2.ana);
    }
    if (xtSwitchInt("XT_OSC1OFF", 0) != 0) c.on = false;
    c.tvaOn = xtSwitchInt("XT_TVA_ON", c.tvaOn ? 1 : 0) != 0;
    if (const char* e = std::getenv("XT_TVA"))
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d", &c.tvaLevel, &c.tvaLevelKF, &c.tvaLevelLfo, &c.tvaPan, &c.tvaPanKF, &c.tvaPanLfo, &c.mfxSend);
    if (const char* e = std::getenv("XT_BUS")) {
        int parallel = 1;
        std::sscanf(e, "%d,%d,%d,%d,%d", &c.chorusSend, &c.reverbSend, &c.outputAssign, &parallel, &c.outGainTg);
        c.parallel = parallel != 0;
    }
    if (const char* e = std::getenv("XT_LFO5")) {
        int ks = 0;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d", &c.tvaLfoWave, &c.tvaLfoRate, &c.tvaLfoOffset, &c.tvaLfoDelay, &c.tvaLfoFadeMode, &c.tvaLfoFade, &ks);
        c.tvaLfoKeySync = ks != 0;
    }
    if (const char* e = std::getenv("XT_MOD")) {
        c.mod.on = true;
        std::sscanf(e, "%d,%d,%d,%d", &c.mod.type, &c.mod.level, &c.mod.attack, &c.mod.release);
    }
    c.structure = xtSwitchInt("XT_STRUCT", c.structure);
    c.patchTempo = xtSwitchInt("XT_TEMPO", c.patchTempo);
    if (const char* e = std::getenv("XT_HOST")) { std::sscanf(e, "%lf,%lf,%d", &hostBpm, &hostPpq, &hostMoving); c.clockSource = 1; }
    if (const char* e = std::getenv("XT_SYNC")) {
        int s1 = 0, s2 = 0;
        std::sscanf(e, "%d,%d,%d,%d", &s1, &c.origTempo, &s2, &c.osc2.origTempo);
        c.tempoSync = s1 != 0;
        c.osc2.tempoSync = s2 != 0;
    }
    if (const char* e = std::getenv("XT_RATE")) std::sscanf(e, "%d,%d", &c.lfoRate, &c.osc2.lfoRate);
    return 0;
}

int XtSynthCli::osc2Knobs(int, char**) {
    {
        XtSynth::OscControls& o = c.osc2;
        if (const char* e = std::getenv("XT_PENV2")) std::sscanf(e, "%d,%d,%d,%d,%d", &o.pAttack, &o.pDecay, &o.pSustain, &o.pRelease, &o.pDepth);
        if (const char* e = std::getenv("XT_TENV2")) std::sscanf(e, "%d,%d,%d,%d,%d", &o.tAttack, &o.tDecay, &o.tSustain, &o.tRelease, &o.tDepth);
        if (const char* e = std::getenv("XT_FENV2")) std::sscanf(e, "%d,%d,%d,%d,%d", &o.fAttack, &o.fDecay, &o.fSustain, &o.fRelease, &o.fDepth);
        if (const char* e = std::getenv("XT_LFO2")) {
            int ks = 1;
            std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d", &o.lfoWave, &o.lfoRate, &o.lfoPitchDepth, &o.lfoDelay, &o.lfoFadeMode, &o.lfoFade, &o.lfoOffset, &ks);
            o.lfoKeySync = ks != 0;
        }
        if (const char* e = std::getenv("XT_OLEV2")) std::sscanf(e, "%d,%d,%d,%d", &o.oscLevel, &o.oscLevelKF, &o.oscLevelLfoDepth, &o.waveGain);
        if (const char* e = std::getenv("XT_OENV2"))
            std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d", &o.oAttack, &o.oDecay, &o.oSustain, &o.oRelease, &o.oASens, &o.oDSens, &o.oRSens, &o.oTimeKF);
        if (const char* e = std::getenv("XT_VEL2")) std::sscanf(e, "%d,%d", &o.oscVelSens, &o.oscVelCurve);
        if (const char* e = std::getenv("XT_PITCH2")) std::sscanf(e, "%d,%d,%d,%d", &o.oscPitch, &o.pitchKF, &o.oscCoarse, &o.oscFine);
        o.randomPitch = xtSwitchInt("XT_TUNE2", o.randomPitch);
        if (const char* e = std::getenv("XT_OSC2"))   // OSC 2's as XT_OSC
            std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d", &o.oscTime, &o.oscTimeOffset, &o.oscTimeKF, &o.oscFormant, &o.oscFormantKF,
                        &o.energy, &o.lfoTimeDepth, &o.lfoFormantDepth);
        oscPlayFromSwitches(o, "2");
        if (const char* e = std::getenv("XT_LOOP2")) {
            o.loop = true;
            std::sscanf(e, "%d,%f,%f", &o.loopMode, &o.loopStart, &o.loopEnd);
        }
        o.rootKey = xtSwitchInt("XT_KEY2", o.rootKey);
    }
    return 0;
}

int XtSynthCli::playKnobs(int, char**) {
    if (const char* e = std::getenv("XT_OLEV"))
        std::sscanf(e, "%d,%d,%d,%d", &c.oscLevel, &c.oscLevelKF, &c.oscLevelLfoDepth, &c.waveGain);
    if (const char* e = std::getenv("XT_OENV"))
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d", &c.oAttack, &c.oDecay, &c.oSustain, &c.oRelease, &c.oASens, &c.oDSens, &c.oRSens, &c.oTimeKF);
    if (const char* e = std::getenv("XT_VEL"))
        std::sscanf(e, "%d,%d,%d,%d", &c.ampVelSens, &c.ampVelCurve, &c.oscVelSens, &c.oscVelCurve);
    noteVel = (float)xtSwitchInt("XT_VELOCITY", 127) / 127.0f;
    oscPlayFromSwitches(c, "");
    if (const char* e = std::getenv("XT_LOOP")) {
        c.loop = true;
        std::sscanf(e, "%d,%f,%f", &c.loopMode, &c.loopStart, &c.loopEnd);
    }
    if (const char* e = std::getenv("XT_PORTA")) {
        c.portamento = true;
        std::sscanf(e, "%d,%d,%d,%d", &c.portaMode, &c.portaType, &c.portaTime, &c.portaVeloSens);
    }
    if (const char* e = std::getenv("XT_PITCH"))
        std::sscanf(e, "%f,%d,%d,%d,%d,%d", &c.pitchSemis, &c.oscPitch, &c.pitchKF, &c.oscCoarse, &c.oscFine, &c.rootKey);
    if (const char* e = std::getenv("XT_TUNE"))
        std::sscanf(e, "%d,%d,%d,%d,%d", &c.patchCoarse, &c.patchFine, &c.randomPitch, &c.bendUp, &c.bendDown);
    if (const char* e = std::getenv("XT_SCALE")) {
        c.scaleTune = true;
        int* t = c.scale;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", t, t + 1, t + 2, t + 3, t + 4, t + 5, t + 6, t + 7, t + 8, t + 9, t + 10, t + 11);
    }
    if (const char* e = std::getenv("XT_MONO")) {
        int m = 0, l = 1;
        std::sscanf(e, "%d,%d,%d", &m, &l, &c.octave);
        c.mono = m != 0;
        c.legato = l != 0;
    }
    return 0;
}

int XtSynthCli::controllers(int, char**) {
    if (const char* e = std::getenv("XT_BEND")) std::sscanf(e, "%d@%ld", &bendValue, &bendAt);
    if (const char* e = std::getenv("XT_MATRIX")) {
        std::string t = e;
        for (int i = 0; i < 8 && !t.empty(); ++i) {
            XtMatrixControl& x = c.matrix[i];
            std::sscanf(t.c_str(), "%d,%d,%d,%d,%d", &x.source, &x.dest[0], &x.sens[0], &x.dest[1], &x.sens[1]);
            const size_t semi = t.find(';');
            t = semi == std::string::npos ? std::string() : t.substr(semi + 1);
        }
    }
    if (const char* e = std::getenv("XT_ASSIGN")) {
        int* a = c.assign;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", a, a + 1, a + 2, a + 3, a + 4, a + 5, a + 6, a + 7, a + 8, a + 9, a + 10, a + 11);
    }
    syn.setControls(c);
    if (const char* e = std::getenv("XT_PRESS")) {
        int ch = 0, key = -1, poly = 0;
        std::sscanf(e, "%d,%d,%d", &ch, &key, &poly);
        syn.channelPressure(ch);
        if (key >= 0) syn.polyPressure(key, poly);
    }
    if (const char* e = std::getenv("XT_CC")) {
        int c7 = 127, c11 = 127, c10 = 64;
        std::sscanf(e, "%d,%d,%d", &c7, &c11, &c10);
        syn.controller(7, c7);
        syn.controller(11, c11);
        syn.controller(10, c10);
    }
    modLater = c;
    if (const char* e = std::getenv("XT_MOD_AT")) {
        int on = 1;
        std::sscanf(e, "%ld,%d,%d,%d,%d,%d", &modAt, &on, &modLater.mod.type, &modLater.mod.level, &modLater.mod.attack, &modLater.mod.release);
        modLater.mod.on = on != 0;
    }
    if (const char* e = std::getenv("XT_STRUCT_AT")) std::sscanf(e, "%ld,%d", &modAt, &modLater.structure);
    return 0;
}
#endif
