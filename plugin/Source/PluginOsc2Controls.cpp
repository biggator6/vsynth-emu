// OSC 2's own controls to the parameters.  Moved as they stood from xtControls and setControls (v190); the read is a
// table beside OSC 1's from v664 (kOsc2Fields, PluginControlsRead.cpp).
#include "PluginProcessor.h"
#include "PluginParamIds.h"

void VSynthEmuProcessor::writeOsc2Controls(const XtSynth::Controls& c) {
    {   // OSC 2's own knobs
        const XtSynth::OscControls& o = c.osc2;
        using Params::oscId;
        set(oscId(1, Params::kOscSwitch), o.on ? 1 : 0);
        set(oscId(1, Params::kOscType), o.oscType);
        set(oscId(1, Params::kAnaWave), o.ana.wave);
        set(oscId(1, Params::kAnaImpact), o.ana.impact);
        set(oscId(1, Params::kAnaPw), o.ana.pw);
        set(oscId(1, Params::kAnaPwKF), o.ana.pwKf * 10);
        set(oscId(1, Params::kAnaPwLfo), o.ana.pwLfo);
        set(oscId(1, Params::kAnaPwEnv), o.ana.pwEnv);
        set(oscId(1, Params::kAnaFat), o.ana.fat);
        set(oscId(1, Params::kAnaFatKF), o.ana.fatKf * 10);
        set(oscId(1, Params::kAnaFatLfo), o.ana.fatLfo);
        set(oscId(1, Params::kAnaFatEnv), o.ana.fatEnv);
        set(oscId(1, Params::kAnaDetune), o.ana.detune);
        set(oscId(1, Params::kAnaSubOct), o.ana.subOctave);
        set(oscId(1, Params::kAnaSubLevel), o.ana.subLevel);
        set(oscId(1, Params::kOscCoarse), o.oscCoarse);
        set(oscId(1, Params::kOscFine), o.oscFine);
        set(oscId(1, Params::kOscPitch), o.oscPitch);
        set(oscId(1, Params::kPitchKF), o.pitchKF);
        set(oscId(1, Params::kRandomPitch), o.randomPitch);
        set(oscId(1, Params::kPAttack), o.pAttack);
        set(oscId(1, Params::kPDecay), o.pDecay);
        set(oscId(1, Params::kPSustain), o.pSustain);
        set(oscId(1, Params::kPRelease), o.pRelease);
        set(oscId(1, Params::kPDepth), o.pDepth);
        set(oscId(1, Params::kTAttack), o.tAttack);
        set(oscId(1, Params::kTDecay), o.tDecay);
        set(oscId(1, Params::kTSustain), o.tSustain);
        set(oscId(1, Params::kTRelease), o.tRelease);
        set(oscId(1, Params::kTDepth), o.tDepth);
        set(oscId(1, Params::kFAttack), o.fAttack);
        set(oscId(1, Params::kFDecay), o.fDecay);
        set(oscId(1, Params::kFSustain), o.fSustain);
        set(oscId(1, Params::kFRelease), o.fRelease);
        set(oscId(1, Params::kFDepth), o.fDepth);
        set(oscId(1, Params::kLfoWave), o.lfoWave);
        set(oscId(1, Params::kLfoRate), o.lfoRate);
        set(oscId(1, Params::kLfoDepth), o.lfoPitchDepth);
        set(oscId(1, Params::kLfoTimeDepth), o.lfoTimeDepth);
        set(oscId(1, Params::kLfoFmtDepth), o.lfoFormantDepth);
        set(oscId(1, Params::kLfoDelay), o.lfoDelay);
        set(oscId(1, Params::kLfoFadeMode), o.lfoFadeMode);
        set(oscId(1, Params::kLfoFade), o.lfoFade);
        set(oscId(1, Params::kLfoOffset), o.lfoOffset);
        set(oscId(1, Params::kLfoKeySync), o.lfoKeySync ? 1 : 0);
        set(oscId(1, Params::kOscLevel), o.oscLevel);
        set(oscId(1, Params::kOscLevelKF), o.oscLevelKF);
        set(oscId(1, Params::kOscLevelLfo), o.oscLevelLfoDepth);
        set(oscId(1, Params::kWaveGain), o.waveGain);
        set(oscId(1, Params::kOAttack), o.oAttack);
        set(oscId(1, Params::kODecay), o.oDecay);
        set(oscId(1, Params::kOSustain), o.oSustain);
        set(oscId(1, Params::kORelease), o.oRelease);
        set(oscId(1, Params::kOASens), o.oASens);
        set(oscId(1, Params::kODSens), o.oDSens);
        set(oscId(1, Params::kORSens), o.oRSens);
        set(oscId(1, Params::kOTimeKF), o.oTimeKF);
        set(oscId(1, Params::kOscVelSens), o.oscVelSens);
        set(oscId(1, Params::kOscVelCurve), o.oscVelCurve);
        set(oscId(1, Params::kEnergy), o.energy);
        set(oscId(1, Params::kRootKey), o.rootKey);
        set(oscId(1, Params::kRobot), o.robot ? 1 : 0);
        set(oscId(1, Params::kVari), o.vari ? 1 : 0);
        set(oscId(1, Params::kOscTime), o.oscTime);
        set(oscId(1, Params::kOscTimeOffset), o.oscTimeOffset);
        set(oscId(1, Params::kOscTimeKF), o.oscTimeKF);
        set(oscId(1, Params::kOscFormant), o.oscFormant);
        set(oscId(1, Params::kOscFormantKF), o.oscFormantKF);
        set(oscId(1, Params::kTempoSync), o.tempoSync ? 1 : 0);
        
        set(oscId(1, Params::kTripSw), o.timeTrip ? 1 : 0);
        set(oscId(1, Params::kBeatKeep), o.beatKeep ? 1 : 0);
        set(oscId(1, Params::kLoop), o.loop ? 1 : 0);
        set(oscId(1, Params::kLoopMode), o.loopMode);
        set(oscId(1, Params::kPlaybackMode), o.playbackMode);
    }
}
