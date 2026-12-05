// COSM 1's and COSM 2's controls from and to the parameters.  Moved as they stood from xtControls and setControls (v190).
// The read a table of rows from v664 (ControlReads::Field, PluginControlReads.h), each named by the end of its ID.
#include "PluginProcessor.h"
#include "PluginParamIds.h"

namespace {
using namespace ControlReads;   // the rows' conversions by their names
using Cosm = XtSynth::Controls::Cosm;
using SideBand = Cosm::SideBand;
using CosmEnv = XtSynth::Controls::CosmEnv;

// A COSM's own settings, every type's, and its LFO
const Field<Cosm> kCosmFields[] = {
    { "Switch", &Cosm::on, atHalf }, { "Type", &Cosm::type }, { "ResoOwn", &Cosm::resoOwn },
    { "CutoffOwn", &Cosm::cutoffOwn }, { "Filter", &Cosm::filter }, { "Cutoff", &Cosm::cutoff },
    { "Reso", &Cosm::reso }, { "CutoffKF", &Cosm::kf, kf }, { "CutoffEnv", &Cosm::cutoffEnv },
    { "CutoffLfo", &Cosm::cutoffLfo }, { "ResoEnv", &Cosm::resoEnv }, { "ResoLfo", &Cosm::resoLfo },
    { "DualType", &Cosm::dualType }, { "Dual1Freq", &Cosm::freq1 }, { "Dual1KF", &Cosm::kf1, kf },
    { "Dual1Q", &Cosm::q1 }, { "Dual1Lfo", &Cosm::lfo1 }, { "Dual1Env", &Cosm::env1 }, { "Dual2Freq", &Cosm::freq2 },
    { "Dual2KF", &Cosm::kf2, kf }, { "Dual2Q", &Cosm::q2 }, { "Dual2Lfo", &Cosm::lfo2 }, { "Dual2Env", &Cosm::env2 },
    { "TbCutoff", &Cosm::tbCutoff }, { "TbKF", &Cosm::tbKf, kf }, { "TbLfo", &Cosm::tbLfo },
    { "TbEnv", &Cosm::tbEnv }, { "TbQ", &Cosm::tbQ }, { "TbQFollow", &Cosm::tbQFollow }, { "TbHpf", &Cosm::tbHpf },
    { "TbHpfKF", &Cosm::tbHpfKf, kf }, { "TbHpfLfo", &Cosm::tbHpfLfo }, { "TbHpfEnv", &Cosm::tbHpfEnv },
    { "TbGain", &Cosm::tbGain }, { "CombOctave", &Cosm::combOctave }, { "CombDetune", &Cosm::combDetune },
    { "CombDetuneLfo", &Cosm::combDetuneLfo }, { "CombDetuneEnv", &Cosm::combDetuneEnv },
    { "CombTone", &Cosm::combTone }, { "CombToneLfo", &Cosm::combToneLfo }, { "CombToneEnv", &Cosm::combToneEnv },
    { "ResType", &Cosm::resType }, { "ResSize", &Cosm::resSize }, { "ResSizeKF", &Cosm::resSizeKf, kf },
    { "ResSizeLfo", &Cosm::resSizeLfo }, { "ResSizeEnv", &Cosm::resSizeEnv }, { "ResBalance", &Cosm::resBalance },
    { "ResBalanceLfo", &Cosm::resBalanceLfo }, { "ResBalanceEnv", &Cosm::resBalanceEnv },
    { "FsDepth", &Cosm::fsDepth }, { "FsDepthKF", &Cosm::fsDepthKf, kf }, { "FsDepthLfo", &Cosm::fsDepthLfo },
    { "FsDepthEnv", &Cosm::fsDepthEnv }, { "FsBalance", &Cosm::fsBalance }, { "FsBalanceLfo", &Cosm::fsBalanceLfo },
    { "FsBalanceEnv", &Cosm::fsBalanceEnv }, { "LofiBit", &Cosm::lofiBit }, { "LofiRate", &Cosm::lofiRate },
    { "LofiFilter", &Cosm::lofiFilter }, { "LofiFilterKF", &Cosm::lofiFilterKf, kf },
    { "LofiFilterLfo", &Cosm::lofiFilterLfo }, { "LofiFilterEnv", &Cosm::lofiFilterEnv },
    { "LofiBalance", &Cosm::lofiBalance }, { "LofiBalanceLfo", &Cosm::lofiBalanceLfo },
    { "LofiBalanceEnv", &Cosm::lofiBalanceEnv }, { "CompAttack", &Cosm::compAttack },
    { "CompSustain", &Cosm::compSustain }, { "CompLevel", &Cosm::compLevel }, { "LimThreshold", &Cosm::limThreshold },
    { "LimRatio", &Cosm::limRatio }, { "LimAttack", &Cosm::limAttack }, { "LimRelease", &Cosm::limRelease },
    { "LimLevel", &Cosm::limLevel }, { "WsType", &Cosm::wsType }, { "WsLevel", &Cosm::wsLevel },
    { "WsDrive", &Cosm::wsDrive }, { "WsDriveLfo", &Cosm::wsDriveLfo }, { "WsDriveEnv", &Cosm::wsDriveEnv },
    { "WsTone", &Cosm::wsTone }, { "WsToneKF", &Cosm::wsToneKf, kf }, { "WsToneLfo", &Cosm::wsToneLfo },
    { "WsToneEnv", &Cosm::wsToneEnv }, { "OdType", &Cosm::odType }, { "OdLevel", &Cosm::odLevel },
    { "OdDrive", &Cosm::odDrive }, { "OdDriveLfo", &Cosm::odDriveLfo }, { "OdDriveEnv", &Cosm::odDriveEnv },
    { "OdTone", &Cosm::odTone }, { "OdToneKF", &Cosm::odToneKf, kf }, { "OdToneLfo", &Cosm::odToneLfo },
    { "OdToneEnv", &Cosm::odToneEnv }, { "AmpType", &Cosm::ampType }, { "AmpBass", &Cosm::ampBass },
    { "AmpMiddle", &Cosm::ampMiddle }, { "AmpTreble", &Cosm::ampTreble }, { "AmpLevel", &Cosm::ampLevel },
    { "AmpGain", &Cosm::ampGain }, { "AmpGainLfo", &Cosm::ampGainLfo }, { "AmpGainEnv", &Cosm::ampGainEnv },
    { "SpkType", &Cosm::spkType }, { "LfoWave", &Cosm::lfoWave }, { "LfoRate", &Cosm::lfoRate },
    { "LfoOffset", &Cosm::lfoOffset }, { "LfoDelay", &Cosm::lfoDelay }, { "LfoFadeMode", &Cosm::lfoFadeMode },
    { "LfoFade", &Cosm::lfoFade }, { "LfoKeySync", &Cosm::lfoKeySync, atHalf },
};

// A Side Band Filter's band: what only the first has, what only the second, and what both have
const Field<SideBand> kFirstBandFields[] = { { "Hpf", &SideBand::hpf }, { "SubDetune", &SideBand::subDetune } };
const Field<SideBand> kSecondBandFields[] = { { "Q", &SideBand::q } };
const Field<SideBand> kBandFields[] = {
    { "Lpf", &SideBand::lpf }, { "LpfKF", &SideBand::lpfKf, kf }, { "Octave", &SideBand::octave },
    { "Detune", &SideBand::detune }, { "DetuneLfo", &SideBand::detuneLfo }, { "DetuneOwn", &SideBand::detuneOwn },
    { "DetuneEnv", &SideBand::detuneEnv }, { "Width", &SideBand::width }, { "WidthKF", &SideBand::widthKf, kf },
    { "WidthLfo", &SideBand::widthLfo }, { "WidthOwn", &SideBand::widthOwn }, { "WidthEnv", &SideBand::widthEnv },
};

// A COSM envelope's nine knobs, in the order of Params::kCosmEnvKnobs, which names them
int CosmEnv::* const kEnvKnobs[9] = { &CosmEnv::attack,   &CosmEnv::decay,   &CosmEnv::sustain,
                                      &CosmEnv::release,  &CosmEnv::velCurve, &CosmEnv::velSens,
                                      &CosmEnv::aSens,    &CosmEnv::dSens,    &CosmEnv::rSens };
}  // namespace

void VSynthEmuProcessor::readCosmControls(XtSynth::Controls& c, ControlReads::Run& r) const {
    for (int k = 0; k < 2; ++k) {
        Cosm& m = c.cosm[k];
        r.takeAll(m, kCosmFields, [k](const juce::String& end) { return Params::cosmId(k, end.toRawUTF8()); });
        for (int t = 0; t < 2; ++t) {
            const auto band = [k, t](const juce::String& end) {
                return Params::cosmId(k, "Sb") + juce::String(t + 1) + end;
            };
            if (t == 0) r.takeAll(m.sb[t], kFirstBandFields, band);
            else r.takeAll(m.sb[t], kSecondBandFields, band);
            r.takeAll(m.sb[t], kBandFields, band);
        }
        for (int ab = 0; ab < 2; ++ab) {
            CosmEnv& e = ab == 0 ? m.envA : m.envB;
            const auto env = [k, ab](const char* end) { return Params::cosmId(k, ab == 0 ? "EnvA" : "EnvB") + end; };
            for (int i = 0; i < 9; ++i) e.*kEnvKnobs[i] = r.knob([&] { return env(Params::kCosmEnvKnobs[i]); });
            e.timeKF = r.kf([&] { return env("TimeKF"); });
        }
    }
}

void VSynthEmuProcessor::writeCosmControls(const XtSynth::Controls& c) {
    for (int k = 0; k < 2; ++k) {
        using Params::cosmId;
        const XtSynth::Controls::Cosm& m = c.cosm[k];
        set(cosmId(k, "Switch"), m.on ? 1 : 0);
        set(cosmId(k, "Type"), m.type);
        set(cosmId(k, "ResoOwn"), m.resoOwn);
        set(cosmId(k, "CutoffOwn"), m.cutoffOwn);
        set(cosmId(k, "Filter"), m.filter);
        set(cosmId(k, "Cutoff"), m.cutoff);
        set(cosmId(k, "Reso"), m.reso);
        set(cosmId(k, "CutoffKF"), m.kf);
        set(cosmId(k, "CutoffEnv"), m.cutoffEnv);
        set(cosmId(k, "CutoffLfo"), m.cutoffLfo);
        set(cosmId(k, "ResoEnv"), m.resoEnv);
        set(cosmId(k, "ResoLfo"), m.resoLfo);
        set(cosmId(k, "DualType"), m.dualType);
        set(cosmId(k, "Dual1Freq"), m.freq1); set(cosmId(k, "Dual1KF"), m.kf1); set(cosmId(k, "Dual1Q"), m.q1);
        set(cosmId(k, "Dual1Lfo"), m.lfo1); set(cosmId(k, "Dual1Env"), m.env1);
        set(cosmId(k, "Dual2Freq"), m.freq2); set(cosmId(k, "Dual2KF"), m.kf2); set(cosmId(k, "Dual2Q"), m.q2);
        set(cosmId(k, "Dual2Lfo"), m.lfo2); set(cosmId(k, "Dual2Env"), m.env2);
        set(cosmId(k, "TbCutoff"), m.tbCutoff); set(cosmId(k, "TbKF"), m.tbKf); set(cosmId(k, "TbLfo"), m.tbLfo);
        set(cosmId(k, "TbEnv"), m.tbEnv); set(cosmId(k, "TbQ"), m.tbQ); set(cosmId(k, "TbQFollow"), m.tbQFollow);
        set(cosmId(k, "TbHpf"), m.tbHpf); set(cosmId(k, "TbHpfKF"), m.tbHpfKf); set(cosmId(k, "TbHpfLfo"), m.tbHpfLfo);
        set(cosmId(k, "TbHpfEnv"), m.tbHpfEnv); set(cosmId(k, "TbGain"), m.tbGain);
        set(cosmId(k, "CombOctave"), m.combOctave); set(cosmId(k, "CombDetune"), m.combDetune);
        set(cosmId(k, "CombDetuneLfo"), m.combDetuneLfo); set(cosmId(k, "CombDetuneEnv"), m.combDetuneEnv);
        set(cosmId(k, "CombTone"), m.combTone); set(cosmId(k, "CombToneLfo"), m.combToneLfo); set(cosmId(k, "CombToneEnv"), m.combToneEnv);
        set(cosmId(k, "ResType"), m.resType); set(cosmId(k, "ResSize"), m.resSize); set(cosmId(k, "ResSizeKF"), m.resSizeKf);
        set(cosmId(k, "ResSizeLfo"), m.resSizeLfo); set(cosmId(k, "ResSizeEnv"), m.resSizeEnv); set(cosmId(k, "ResBalance"), m.resBalance);
        set(cosmId(k, "ResBalanceLfo"), m.resBalanceLfo); set(cosmId(k, "ResBalanceEnv"), m.resBalanceEnv);
        set(cosmId(k, "FsDepth"), m.fsDepth); set(cosmId(k, "FsDepthKF"), m.fsDepthKf); set(cosmId(k, "FsDepthLfo"), m.fsDepthLfo);
        set(cosmId(k, "FsDepthEnv"), m.fsDepthEnv); set(cosmId(k, "FsBalance"), m.fsBalance);
        set(cosmId(k, "FsBalanceLfo"), m.fsBalanceLfo); set(cosmId(k, "FsBalanceEnv"), m.fsBalanceEnv);
        set(cosmId(k, "LofiBit"), m.lofiBit); set(cosmId(k, "LofiRate"), m.lofiRate); set(cosmId(k, "LofiFilter"), m.lofiFilter);
        set(cosmId(k, "LofiFilterKF"), m.lofiFilterKf); set(cosmId(k, "LofiFilterLfo"), m.lofiFilterLfo);
        set(cosmId(k, "LofiFilterEnv"), m.lofiFilterEnv); set(cosmId(k, "LofiBalance"), m.lofiBalance);
        set(cosmId(k, "LofiBalanceLfo"), m.lofiBalanceLfo); set(cosmId(k, "LofiBalanceEnv"), m.lofiBalanceEnv);
        set(cosmId(k, "CompAttack"), m.compAttack); set(cosmId(k, "CompSustain"), m.compSustain); set(cosmId(k, "CompLevel"), m.compLevel);
        set(cosmId(k, "LimThreshold"), m.limThreshold); set(cosmId(k, "LimRatio"), m.limRatio); set(cosmId(k, "LimAttack"), m.limAttack);
        set(cosmId(k, "LimRelease"), m.limRelease); set(cosmId(k, "LimLevel"), m.limLevel);
        set(cosmId(k, "WsType"), m.wsType); set(cosmId(k, "WsLevel"), m.wsLevel); set(cosmId(k, "WsDrive"), m.wsDrive);
        set(cosmId(k, "WsDriveLfo"), m.wsDriveLfo); set(cosmId(k, "WsDriveEnv"), m.wsDriveEnv); set(cosmId(k, "WsTone"), m.wsTone);
        set(cosmId(k, "WsToneKF"), m.wsToneKf); set(cosmId(k, "WsToneLfo"), m.wsToneLfo); set(cosmId(k, "WsToneEnv"), m.wsToneEnv);
        set(cosmId(k, "OdType"), m.odType); set(cosmId(k, "OdLevel"), m.odLevel); set(cosmId(k, "OdDrive"), m.odDrive);
        set(cosmId(k, "OdDriveLfo"), m.odDriveLfo); set(cosmId(k, "OdDriveEnv"), m.odDriveEnv); set(cosmId(k, "OdTone"), m.odTone);
        set(cosmId(k, "OdToneKF"), m.odToneKf); set(cosmId(k, "OdToneLfo"), m.odToneLfo); set(cosmId(k, "OdToneEnv"), m.odToneEnv);
        set(cosmId(k, "AmpType"), m.ampType); set(cosmId(k, "AmpBass"), m.ampBass); set(cosmId(k, "AmpMiddle"), m.ampMiddle);
        set(cosmId(k, "AmpTreble"), m.ampTreble); set(cosmId(k, "AmpLevel"), m.ampLevel); set(cosmId(k, "AmpGain"), m.ampGain);
        set(cosmId(k, "AmpGainLfo"), m.ampGainLfo); set(cosmId(k, "AmpGainEnv"), m.ampGainEnv);
        set(cosmId(k, "SpkType"), m.spkType);
        for (int t = 0; t < 2; ++t) {
            const XtSynth::Controls::Cosm::SideBand& b = m.sb[t];
            const juce::String id = cosmId(k, "Sb") + juce::String(t + 1);
            set(id + "SubDetune", b.subDetune);
            if (t == 0) { set(id + "Hpf", b.hpf); set(id + "SubDetune", b.subDetune); }
            else set(id + "Q", b.q);
            set(id + "Lpf", b.lpf); set(id + "LpfKF", b.lpfKf); set(id + "Octave", b.octave);
            set(id + "Detune", b.detune); set(id + "DetuneLfo", b.detuneLfo); set(id + "DetuneOwn", b.detuneOwn); set(id + "DetuneEnv", b.detuneEnv);
            set(id + "Width", b.width); set(id + "WidthKF", b.widthKf); set(id + "WidthLfo", b.widthLfo);
            set(id + "WidthOwn", b.widthOwn); set(id + "WidthEnv", b.widthEnv);
        }
        for (int ab = 0; ab < 2; ++ab) {
            const XtSynth::Controls::CosmEnv& e = ab == 0 ? m.envA : m.envB;
            const juce::String id = cosmId(k, ab == 0 ? "EnvA" : "EnvB");
            const int* const f[9] = { &e.attack, &e.decay, &e.sustain, &e.release, &e.velCurve, &e.velSens, &e.aSens, &e.dSens, &e.rSens };
            for (int i = 0; i < 9; ++i) set(id + Params::kCosmEnvKnobs[i], *f[i]);
            set(id + "TimeKF", e.timeKF);
        }
        set(cosmId(k, "LfoWave"), m.lfoWave);
        set(cosmId(k, "LfoRate"), m.lfoRate);
        set(cosmId(k, "LfoOffset"), m.lfoOffset);
        set(cosmId(k, "LfoDelay"), m.lfoDelay);
        set(cosmId(k, "LfoFadeMode"), m.lfoFadeMode);
        set(cosmId(k, "LfoFade"), m.lfoFade);
        set(cosmId(k, "LfoKeySync"), m.lfoKeySync ? 1 : 0);
    }
}
