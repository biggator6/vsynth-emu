// The parameters into XtSynth's controls: OSC 1's knobs, the tuning, tempo, loop, portamento, keys and MOD; the patch TVA,
// LFO 5, the Matrix, the assigns, the envelopes and the LFO; OSC 2's own; the OSCs' envelopes' velocity.  Moved as they
// stood from xtControls (v190), which calls them in its order.  From v664 each reader is a table of rows (parameter,
// field, how its value becomes the field's: ControlReads::Field) read through a ControlReads::Run, by the list of
// parameters looked up once, as every block does, or by name.  Each row keeps what its line did: OSC 1's envelope and
// LFO values cut to whole numbers where OSC 2's are rounded, as they always were.
#include "PluginProcessor.h"
#include "PluginParamIds.h"
#include <algorithm>
#include <array>

// A parameter's value as the synth takes it: a MIDI edit's while the message thread hasn't handed it on (v462)
float VSynthEmuProcessor::raw(const juce::String& id) const {
    return midi_.edits.read(apvts.getRawParameterValue(id));
}

namespace {
using namespace ControlReads;   // the rows' conversions by their names
using Controls = XtSynth::Controls;
using Osc = XtSynth::OscControls;
using EnvVelocity = Osc::EnvVelocity;

// OSC 1's knobs, the patch's tuning, tempo, loop, portamento and keys.  Pitch Shift to the cent and the Patch Tempo to
// BPM × 10, snapped to the parameters' steps; a loop's ends not to a step: a wave's own loop is to the sample
const Field<Controls> kOscFields[] = {
    { Params::kPitchShift, &Controls::pitchSemis, toCent },
    { Params::kOscTime, &Controls::oscTime }, { Params::kOscTimeOffset, &Controls::oscTimeOffset },
    { Params::kOscTimeKF, &Controls::oscTimeKF, kf }, { Params::kOscFormant, &Controls::oscFormant },
    { Params::kOscFormantKF, &Controls::oscFormantKF, kf }, { Params::kOscType, &Controls::oscType },
    { Params::kOscCoarse, &Controls::oscCoarse }, { Params::kOscFine, &Controls::oscFine },
    { Params::kOscPitch, &Controls::oscPitch }, { Params::kPitchKF, &Controls::pitchKF, kf },
    { Params::kRandomPitch, &Controls::randomPitch }, { Params::kPatchCoarse, &Controls::patchCoarse },
    { Params::kPatchFine, &Controls::patchFine }, { Params::kBendUp, &Controls::bendUp },
    { Params::kBendDown, &Controls::bendDown }, { Params::kScaleTune, &Controls::scaleTune, atHalf },
    { Params::kPatchTempo, &Controls::patchTempo, tenths },
    { Params::kClockSource, &Controls::clockSource }, { Params::kTempoSync, &Controls::tempoSync, atHalf },
    { Params::kOrigTempo, &Controls::origTempo, tenThousands }, { Params::kTripSw, &Controls::timeTrip, atHalf },
    { Params::kBeatKeep, &Controls::beatKeep, atHalf }, { Params::kLoop, &Controls::loop, atHalf },
    { Params::kLoopMode, &Controls::loopMode }, { Params::kLoopStart, &Controls::loopStart, hundredth },
    { Params::kLoopEnd, &Controls::loopEnd, hundredth }, { Params::kStartOffset, &Controls::startOffset },
    { Params::kPlaybackMode, &Controls::playbackMode }, { Params::kPorta, &Controls::portamento, atHalf },
    { Params::kPortaMode, &Controls::portaMode }, { Params::kPortaType, &Controls::portaType },
    { Params::kPortaTime, &Controls::portaTime }, { Params::kPortaVeloSens, &Controls::portaVeloSens },
    { Params::kMonoPoly, &Controls::mono, zeroKnob }, { Params::kLegato, &Controls::legato, atHalf },
    { Params::kOctave, &Controls::octave }, { Params::kStructure, &Controls::structure },
};

// An analog OSC's knobs, either OSC's: the keyfollows as the patch stores them
const Field<XtAnalogParams> kAnaFields[] = {
    { Params::kAnaWave, &XtAnalogParams::wave }, { Params::kAnaImpact, &XtAnalogParams::impact },
    { Params::kAnaPw, &XtAnalogParams::pw }, { Params::kAnaPwKF, &XtAnalogParams::pwKf, kfTenth },
    { Params::kAnaPwLfo, &XtAnalogParams::pwLfo }, { Params::kAnaPwEnv, &XtAnalogParams::pwEnv },
    { Params::kAnaFat, &XtAnalogParams::fat }, { Params::kAnaFatKF, &XtAnalogParams::fatKf, kfTenth },
    { Params::kAnaFatLfo, &XtAnalogParams::fatLfo }, { Params::kAnaFatEnv, &XtAnalogParams::fatEnv },
    { Params::kAnaDetune, &XtAnalogParams::detune }, { Params::kAnaSubOct, &XtAnalogParams::subOctave },
    { Params::kAnaSubLevel, &XtAnalogParams::subLevel },
};

const Field<XtModParams> kModFields[] = {
    { Params::kModSwitch, &XtModParams::on, atHalf }, { Params::kModType, &XtModParams::type },
    { Params::kModLevel, &XtModParams::level }, { Params::kModAttack, &XtModParams::attack },
    { Params::kModRelease, &XtModParams::release },
};

// The patch TVA and its LFO, the amp envelope, OSC 1's envelopes, level, TVA envelope and LFO; Robot Voice (SOLO)
const Field<Controls> kToneFields[] = {
    { Params::kEnergy, &Controls::energy }, { Params::kRootKey, &Controls::rootKey, cut },
    { Params::kTvaSwitch, &Controls::tvaOn, atHalf }, { Params::kTvaChoSend, &Controls::chorusSend },
    { Params::kTvaRevSend, &Controls::reverbSend }, { Params::kOutputAssign, &Controls::outputAssign },
    { Params::kOutputMode, &Controls::parallel, anyKnob }, { Params::kTvaLevel, &Controls::tvaLevel },
    { Params::kTvaLevelKF, &Controls::tvaLevelKF, kf }, { Params::kTvaLevelLfo, &Controls::tvaLevelLfo },
    { Params::kTvaPan, &Controls::tvaPan }, { Params::kTvaPanKF, &Controls::tvaPanKF, kf },
    { Params::kTvaPanLfo, &Controls::tvaPanLfo }, { Params::kMfxSend, &Controls::mfxSend },
    { Params::kTvaLfoWave, &Controls::tvaLfoWave }, { Params::kTvaLfoRate, &Controls::tvaLfoRate },
    { Params::kTvaLfoOffset, &Controls::tvaLfoOffset }, { Params::kTvaLfoDelay, &Controls::tvaLfoDelay },
    { Params::kTvaLfoMode, &Controls::tvaLfoFadeMode }, { Params::kTvaLfoFade, &Controls::tvaLfoFade },
    { Params::kTvaLfoSync, &Controls::tvaLfoKeySync, atHalf }, { Params::kAttack, &Controls::attack, cut },
    { Params::kDecay, &Controls::decay, cut }, { Params::kSustain, &Controls::sustain, cut },
    { Params::kRelease, &Controls::release, cut }, { Params::kAttackSens, &Controls::aSens, cut },
    { Params::kDecaySens, &Controls::dSens, cut }, { Params::kReleaseSens, &Controls::rSens, cut },
    { Params::kTimeKF, &Controls::timeKF, kf }, { Params::kPAttack, &Controls::pAttack, cut },
    { Params::kPDecay, &Controls::pDecay, cut }, { Params::kPSustain, &Controls::pSustain, cut },
    { Params::kPRelease, &Controls::pRelease, cut }, { Params::kPDepth, &Controls::pDepth, cut },
    { Params::kTAttack, &Controls::tAttack }, { Params::kTDecay, &Controls::tDecay },
    { Params::kTSustain, &Controls::tSustain }, { Params::kTRelease, &Controls::tRelease },
    { Params::kTDepth, &Controls::tDepth }, { Params::kFAttack, &Controls::fAttack },
    { Params::kFDecay, &Controls::fDecay }, { Params::kFSustain, &Controls::fSustain },
    { Params::kFRelease, &Controls::fRelease }, { Params::kFDepth, &Controls::fDepth },
    { Params::kLfoTimeDepth, &Controls::lfoTimeDepth }, { Params::kLfoFmtDepth, &Controls::lfoFormantDepth },
    { Params::kOscLevel, &Controls::oscLevel }, { Params::kOscLevelKF, &Controls::oscLevelKF, kf },
    { Params::kOscLevelLfo, &Controls::oscLevelLfoDepth }, { Params::kWaveGain, &Controls::waveGain },
    { Params::kOAttack, &Controls::oAttack }, { Params::kODecay, &Controls::oDecay },
    { Params::kOSustain, &Controls::oSustain }, { Params::kORelease, &Controls::oRelease },
    { Params::kOASens, &Controls::oASens }, { Params::kODSens, &Controls::oDSens },
    { Params::kORSens, &Controls::oRSens }, { Params::kOTimeKF, &Controls::oTimeKF, kf },
    { Params::kOscVelSens, &Controls::oscVelSens }, { Params::kOscVelCurve, &Controls::oscVelCurve },
    { Params::kAmpVelSens, &Controls::ampVelSens }, { Params::kAmpVelCurve, &Controls::ampVelCurve },
    { Params::kRobot, &Controls::robot, overHalf }, { Params::kVari, &Controls::vari, overHalf },
    { Params::kLfoWave, &Controls::lfoWave, cut }, { Params::kLfoRate, &Controls::lfoRate, cut },
    { Params::kLfoDepth, &Controls::lfoPitchDepth, cut }, { Params::kLfoDelay, &Controls::lfoDelay, cut },
    { Params::kLfoFadeMode, &Controls::lfoFadeMode, cut }, { Params::kLfoFade, &Controls::lfoFade, cut },
    { Params::kLfoOffset, &Controls::lfoOffset, cut }, { Params::kLfoKeySync, &Controls::lfoKeySync, overHalf },
    { Params::kOscSwitch, &Controls::on, atHalf },
};

// OSC 2's own knobs, each named by OSC 1's ID of it (osc2Id makes OSC 2's)
const Field<Osc> kOsc2Fields[] = {
    { Params::kOscSwitch, &Osc::on, atHalf }, { Params::kOscType, &Osc::oscType },
    { Params::kOscCoarse, &Osc::oscCoarse }, { Params::kOscFine, &Osc::oscFine },
    { Params::kOscPitch, &Osc::oscPitch }, { Params::kPitchKF, &Osc::pitchKF, kf },
    { Params::kRandomPitch, &Osc::randomPitch }, { Params::kPAttack, &Osc::pAttack },
    { Params::kPDecay, &Osc::pDecay }, { Params::kPSustain, &Osc::pSustain }, { Params::kPRelease, &Osc::pRelease },
    { Params::kPDepth, &Osc::pDepth }, { Params::kTAttack, &Osc::tAttack }, { Params::kTDecay, &Osc::tDecay },
    { Params::kTSustain, &Osc::tSustain }, { Params::kTRelease, &Osc::tRelease }, { Params::kTDepth, &Osc::tDepth },
    { Params::kFAttack, &Osc::fAttack }, { Params::kFDecay, &Osc::fDecay }, { Params::kFSustain, &Osc::fSustain },
    { Params::kFRelease, &Osc::fRelease }, { Params::kFDepth, &Osc::fDepth }, { Params::kLfoWave, &Osc::lfoWave },
    { Params::kLfoRate, &Osc::lfoRate }, { Params::kLfoDepth, &Osc::lfoPitchDepth },
    { Params::kLfoTimeDepth, &Osc::lfoTimeDepth }, { Params::kLfoFmtDepth, &Osc::lfoFormantDepth },
    { Params::kLfoDelay, &Osc::lfoDelay }, { Params::kLfoFadeMode, &Osc::lfoFadeMode },
    { Params::kLfoFade, &Osc::lfoFade }, { Params::kLfoOffset, &Osc::lfoOffset },
    { Params::kLfoKeySync, &Osc::lfoKeySync, overHalf }, { Params::kOscLevel, &Osc::oscLevel },
    { Params::kOscLevelKF, &Osc::oscLevelKF, kf }, { Params::kOscLevelLfo, &Osc::oscLevelLfoDepth },
    { Params::kWaveGain, &Osc::waveGain }, { Params::kOAttack, &Osc::oAttack }, { Params::kODecay, &Osc::oDecay },
    { Params::kOSustain, &Osc::oSustain }, { Params::kORelease, &Osc::oRelease }, { Params::kOASens, &Osc::oASens },
    { Params::kODSens, &Osc::oDSens }, { Params::kORSens, &Osc::oRSens }, { Params::kOTimeKF, &Osc::oTimeKF, kf },
    { Params::kOscVelSens, &Osc::oscVelSens }, { Params::kOscVelCurve, &Osc::oscVelCurve },
    { Params::kEnergy, &Osc::energy }, { Params::kRootKey, &Osc::rootKey }, { Params::kRobot, &Osc::robot, overHalf },
    { Params::kVari, &Osc::vari, overHalf }, { Params::kOscTime, &Osc::oscTime },
    { Params::kOscTimeOffset, &Osc::oscTimeOffset }, { Params::kOscTimeKF, &Osc::oscTimeKF, kf },
    { Params::kOscFormant, &Osc::oscFormant }, { Params::kOscFormantKF, &Osc::oscFormantKF, kf },
    { Params::kTempoSync, &Osc::tempoSync, atHalf }, { Params::kOrigTempo, &Osc::origTempo, tenThousands },
    { Params::kTripSw, &Osc::timeTrip, atHalf }, { Params::kBeatKeep, &Osc::beatKeep, atHalf },
    { Params::kLoop, &Osc::loop, atHalf }, { Params::kLoopMode, &Osc::loopMode },
    { Params::kLoopStart, &Osc::loopStart, hundredth }, { Params::kLoopEnd, &Osc::loopEnd, hundredth },
    { Params::kStartOffset, &Osc::startOffset }, { Params::kPlaybackMode, &Osc::playbackMode },
};
juce::String osc2Id(const juce::String& osc1) { return Params::oscId(1, osc1); }

// An OSC's pitch, time or formant envelope's velocity and key, each named by the end of its ID
const Field<EnvVelocity> kEnvVelocityFields[] = {
    { "VelCurve", &EnvVelocity::curve },  { "VelSens", &EnvVelocity::sens },
    { "AttackSens", &EnvVelocity::aSens }, { "DecaySens", &EnvVelocity::dSens },
    { "ReleaseSens", &EnvVelocity::rSens }, { "TimeKF", &EnvVelocity::timeKF, kf },
};

// The Matrix's parameters by control: Source, then each destination and its sensitivity
const std::array<std::array<juce::String, 5>, 8>& matrixIds() {
    static const std::array<std::array<juce::String, 5>, 8> ids = [] {
        std::array<std::array<juce::String, 5>, 8> a;
        const char* const ends[5] = { "Source", "Dest1", "Sens1", "Dest2", "Sens2" };
        for (int m = 0; m < 8; ++m)
            for (size_t i = 0; i < 5; ++i) a[(size_t)m][i] = VSynthEmuProcessor::matrixParamId(m, ends[i]);
        return a;
    }();
    return ids;
}
}  // namespace

void VSynthEmuProcessor::readOscControls(XtSynth::Controls& c, ControlReads::Run& r) const {
    r.takeAll(c, kOscFields, asNamed);
    r.takeAll(c.ana, kAnaFields, asNamed);
    r.takeAll(c.mod, kModFields, asNamed);
    for (int i = 0; i < 12; ++i) c.scale[i] = r.knob(Params::kScaleTunes[i]);
}

void VSynthEmuProcessor::readToneControls(XtSynth::Controls& c, ControlReads::Run& r) const {
    r.takeAll(c, kToneFields, asNamed);
    const auto& mxIds = matrixIds();
    for (size_t m = 0; m < 8; ++m) {
        XtMatrixControl& x = c.matrix[m];
        x.source = r.knob(mxIds[m][0]);
        x.dest[0] = r.knob(mxIds[m][1]); x.sens[0] = r.knob(mxIds[m][2]);
        x.dest[1] = r.knob(mxIds[m][3]); x.sens[1] = r.knob(mxIds[m][4]);
    }
    for (int i = 0; i < kAssigns; ++i) c.assign[i] = r.knob(assignParamId(i));
}

void VSynthEmuProcessor::readOsc2Controls(XtSynth::Controls& c, ControlReads::Run& r) const {
    r.takeAll(c.osc2, kOsc2Fields, osc2Id);
    r.takeAll(c.osc2.ana, kAnaFields, osc2Id);
}

void VSynthEmuProcessor::readEnvVelocity(XtSynth::Controls& c, ControlReads::Run& r) const {
    for (int k = 0; k < 2; ++k) {   // each OSC's pitch, time and formant envelopes' velocity and key
        XtSynth::OscControls& o = k ? c.osc2 : c;
        XtSynth::OscControls::EnvVelocity* v[3] = { &o.pVel, &o.tVel, &o.fVel };
        static const juce::String kEnvs[3] = { "pitchEnv", "timeEnv", "formantEnv" };
        for (int e = 0; e < 3; ++e) {
            const auto named = [k, e](const juce::String& end) { return Params::oscId(k, kEnvs[e] + end); };
            r.takeAll(*v[e], kEnvVelocityFields, named);
        }
    }
}

XtSynth::Controls VSynthEmuProcessor::readControls(ControlReads::Run& r) const {
    XtSynth::Controls c;
    // The parts (PluginControlsRead.cpp, PluginCosmControls.cpp, v190)
    readOscControls(c, r);
    readCosmControls(c, r);
    readToneControls(c, r);
    readOsc2Controls(c, r);
    readEnvVelocity(c, r);
    readArpControls(c, r);     // PluginArp.cpp, v190
    readMsmControls(c, r);     // PluginMsm.cpp, v193
    readZoneControls(c, r);    // PluginZones.cpp, v195
    return c;
}

// By the list the constructor made (bindControlReads): no lookup and no string, on the audio thread every block
XtSynth::Controls VSynthEmuProcessor::xtControls() const {
    ControlReads::Run r(controlReads_, midi_.edits);
    return readControls(r);
}

XtSynth::Controls VSynthEmuProcessor::controlsByName() const {
    ControlReads::Run r(apvts, midi_.edits, nullptr);
    return readControls(r);
}

// The V-Synth mode's alone: the VC-2's build has none of these parameters, and never reads them
void VSynthEmuProcessor::bindControlReads() {
    if (mode_ != PluginMode::vsynth) return;
    ControlReads::Run r(apvts, midi_.edits, &controlReads_);
    readControls(r);
}

bool VSynthEmuProcessor::controlReadsInOrder() const {
    std::vector<ControlReads::Raw> byName;
    ControlReads::Run named(apvts, midi_.edits, &byName);
    readControls(named);
    ControlReads::Run listed(controlReads_, midi_.edits);
    readControls(listed);
    return listed.tookAll() && byName == controlReads_ && std::ranges::find(byName, nullptr) == byName.end();
}
