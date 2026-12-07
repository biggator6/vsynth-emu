// The XtSynth command line's COSM knobs from the environment (XtSynthCli.h; out of XtSynth.cpp in v674): COSM 1's
// by their names, COSM 2's by the same with 2 after.
#ifdef XT_SYNTH_MAIN
#include "XtSynthCli.h"
#include "XtSynthKnobText.h"
#include <cstdio>
#include <cstdlib>
#include <string>

int XtSynthCli::cosmKnobs(int, char**) {
    for (int k = 0; k < 2; ++k) {                   // COSM 1 (XT_COSM…), COSM 2 (XT_COSM2…)
        XtSynth::Controls::Cosm& m = c.cosm[k];
        const std::string sfx = k ? "2" : "";
        cosmFilters(m, sfx);
        cosmEffects(m, sfx);
        cosmSources(m, sfx);
    }
    return 0;
}

void XtSynthCli::cosmFilters(XtSynth::Controls::Cosm& m, const std::string& sfx) {
    if (const char* e = std::getenv(("XT_COSM" + sfx).c_str())) {   // "filter,cutoff,reso,kf,cutEnv,cutLfo,resoEnv,resoLfo"
        m.on = true;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &m.filter, &m.cutoff, &m.reso, &m.kf, &m.cutoffEnv, &m.cutoffLfo, &m.resoEnv,
                    &m.resoLfo, &m.type, &m.resoOwn, &m.cutoffOwn);
    }
    if (const char* e = std::getenv(("XT_DUAL" + sfx).c_str())) {   // "type,freq1,kf1,q1,lfo1,env1,freq2,kf2,q2,lfo2,env2"
        m.on = true;
        m.type = 2;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &m.dualType, &m.freq1, &m.kf1, &m.q1, &m.lfo1, &m.env1, &m.freq2, &m.kf2,
                    &m.q2, &m.lfo2, &m.env2);
    }
    if (const char* e = std::getenv(("XT_TB" + sfx).c_str())) {     // "cutoff,kf,lfo,env,q,qFollow,hpf,hpfKf,hpfLfo,hpfEnv,gain"
        m.on = true;
        m.type = 3;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &m.tbCutoff, &m.tbKf, &m.tbLfo, &m.tbEnv, &m.tbQ, &m.tbQFollow, &m.tbHpf,
                    &m.tbHpfKf, &m.tbHpfLfo, &m.tbHpfEnv, &m.tbGain);
    }
    if (const char* e = std::getenv(("XT_COMB" + sfx).c_str())) {   // "octave,detune,detuneLfo,detuneEnv,tone,toneLfo,toneEnv"
        m.on = true;
        m.type = 4;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d", &m.combOctave, &m.combDetune, &m.combDetuneLfo, &m.combDetuneEnv, &m.combTone, &m.combToneLfo,
                    &m.combToneEnv);
    }
}

void XtSynthCli::cosmEffects(XtSynth::Controls::Cosm& m, const std::string& sfx) {
    if (const char* e = std::getenv(("XT_COMP" + sfx).c_str())) {   // "attack,sustain,level"
        m.on = true;
        m.type = 10;
        std::sscanf(e, "%d,%d,%d", &m.compAttack, &m.compSustain, &m.compLevel);
    }
    if (const char* e = std::getenv(("XT_SPK" + sfx).c_str())) {    // "type"
        m.on = true;
        m.type = 15;
        m.spkType = std::atoi(e);
    }
    if (const char* e = std::getenv(("XT_AMP" + sfx).c_str())) {    // "type,bass,middle,treble,level,gain,gainLfo,gainEnv"
        m.on = true;
        m.type = 14;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d", &m.ampType, &m.ampBass, &m.ampMiddle, &m.ampTreble, &m.ampLevel, &m.ampGain,
                    &m.ampGainLfo, &m.ampGainEnv);
    }
    if (const char* e = std::getenv(("XT_OD" + sfx).c_str())) {     // "type,level,drive,driveLfo,driveEnv,tone,toneKf,toneLfo,toneEnv"
        m.on = true;
        m.type = 13;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d", &m.odType, &m.odLevel, &m.odDrive, &m.odDriveLfo, &m.odDriveEnv, &m.odTone,
                    &m.odToneKf, &m.odToneLfo, &m.odToneEnv);
    }
    if (const char* e = std::getenv(("XT_WS" + sfx).c_str())) {     // "type,level,drive,driveLfo,driveEnv,tone,toneKf,toneLfo,toneEnv"
        m.on = true;
        m.type = 12;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d", &m.wsType, &m.wsLevel, &m.wsDrive, &m.wsDriveLfo, &m.wsDriveEnv, &m.wsTone,
                    &m.wsToneKf, &m.wsToneLfo, &m.wsToneEnv);
    }
    if (const char* e = std::getenv(("XT_LIM" + sfx).c_str())) {    // "threshold,ratio,attack,release,level"
        m.on = true;
        m.type = 11;
        std::sscanf(e, "%d,%d,%d,%d,%d", &m.limThreshold, &m.limRatio, &m.limAttack, &m.limRelease, &m.limLevel);
    }
    if (const char* e = std::getenv(("XT_LOFI" + sfx).c_str())) {   // "bit,rate,filter,filterKf,filterLfo,filterEnv,balance,balanceLfo,balanceEnv"
        m.on = true;
        m.type = 9;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d", &m.lofiBit, &m.lofiRate, &m.lofiFilter, &m.lofiFilterKf, &m.lofiFilterLfo,
                    &m.lofiFilterEnv, &m.lofiBalance, &m.lofiBalanceLfo, &m.lofiBalanceEnv);
    }
    if (const char* e = std::getenv(("XT_FS" + sfx).c_str())) {     // "depth,depthKf,depthLfo,depthEnv,balance,balanceLfo,balanceEnv"
        m.on = true;
        m.type = 8;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d", &m.fsDepth, &m.fsDepthKf, &m.fsDepthLfo, &m.fsDepthEnv, &m.fsBalance, &m.fsBalanceLfo,
                    &m.fsBalanceEnv);
    }
    if (const char* e = std::getenv(("XT_RES" + sfx).c_str())) {    // "type,size,sizeKf,sizeLfo,sizeEnv,balance,balanceLfo,balanceEnv"
        m.on = true;
        m.type = 7;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d", &m.resType, &m.resSize, &m.resSizeKf, &m.resSizeLfo, &m.resSizeEnv, &m.resBalance,
                    &m.resBalanceLfo, &m.resBalanceEnv);
    }
}

void XtSynthCli::cosmSources(XtSynth::Controls::Cosm& m, const std::string& sfx) {
    for (int t = 0; t < 2; ++t)
        if (const char* e = std::getenv(("XT_SBF" + std::to_string(t + 1) + sfx).c_str())) {
            XtSynth::Controls::Cosm::SideBand& b = m.sb[t];
            m.on = true;
            m.type = 5 + t;
            xtSideBandFromText(e, t, b);
        }
    if (const char* e = std::getenv(("XT_CENV" + sfx).c_str()))     // the cutoff's envelope "a,d,s,r[,velCurve,velSens]"
        std::sscanf(e, "%d,%d,%d,%d,%d,%d", &m.envA.attack, &m.envA.decay, &m.envA.sustain, &m.envA.release, &m.envA.velCurve, &m.envA.velSens);
    if (const char* e = std::getenv(("XT_CENVB" + sfx).c_str()))    // Env B "a,d,s,r[,velCurve,velSens]"
        std::sscanf(e, "%d,%d,%d,%d,%d,%d", &m.envB.attack, &m.envB.decay, &m.envB.sustain, &m.envB.release, &m.envB.velCurve, &m.envB.velSens);
    if (const char* e = std::getenv(("XT_CLFO" + sfx).c_str())) {   // its LFO "wave,rate,offset,delay,fadeMode,fade,keySync"
        int ks = 0;
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d", &m.lfoWave, &m.lfoRate, &m.lfoOffset, &m.lfoDelay, &m.lfoFadeMode, &m.lfoFade, &ks);
        m.lfoKeySync = ks != 0;
    }
}
#endif
