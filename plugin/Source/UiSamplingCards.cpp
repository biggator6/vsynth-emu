// The SAMPLING page's cards of settings (UiSamplingCards.h)
#include "UiSamplingCards.h"
#include "PluginSetting.h"

namespace {
// What a setting needs before it does anything
bool byLevel(const PluginSampling& s) {
    return s.get(PluginSampling::kTrigger) == static_cast<int>(XtSampler::Trigger::level);
}
bool clicks(const PluginSampling& s) {
    return s.get(PluginSampling::kMetronome) != static_cast<int>(XtMetronome::Type::off);
}
bool counts(const PluginSampling& s) {   // [MAN] p. 111: Count In with MANUAL alone
    return clicks(s) && s.get(PluginSampling::kTrigger) == static_cast<int>(XtSampler::Trigger::manual);
}
constexpr int kNoPreEffect = 0, kCompressor = 1, kLimiter = 2;   // PreEffect Type: OFF, COMP+NS, LMT+NS; and NS
bool compresses(const PluginSampling& s) {
    return s.get(PluginSampling::kPreEffect) == kCompressor;
}
bool limits(const PluginSampling& s) {
    return s.get(PluginSampling::kPreEffect) == kLimiter;
}
bool suppresses(const PluginSampling& s) {   // every type but OFF has the noise suppressor
    return s.get(PluginSampling::kPreEffect) != kNoPreEffect;
}

// The cards' switches, a row each
using SwitchDef = SamplingRows::SwitchDef;
const std::array<SwitchDef, 3> kSetSwitches { {
    { "Input Source", PluginSampling::kSource, { "RESAMPL", "INPUT" }, nullptr },
    { "Sampling Type", PluginSampling::kType, { "STEREO", "MIX", "L", "R" }, nullptr },
    { "Trigger Mode", PluginSampling::kTrigger, { "MANUAL", "MIDI", "LEVEL", "NOTE" }, nullptr },
} };
const std::array<SwitchDef, 2> kPreEffectSwitches { {
    { "PreEffect Type", PluginSampling::kPreEffect, { "OFF", "COMP+NS", "LMT+NS", "NS" }, nullptr },
    { "Limiter Ratio", PluginSampling::kLimitRatio, { "1.5:1", "2:1", "4:1", "100:1" }, limits },
} };
const std::array<SwitchDef, 2> kClickSwitches { {
    { "Metro Type", PluginSampling::kMetronome, { "OFF", "REC", "ALWAYS" }, nullptr },
    { "Count In", PluginSampling::kCountIn, { "OFF", "1 MEASURE", "2 MEASURES" }, counts },

} };

juce::String gainText(const PluginSampling&, int v) {
    return (v > 0 ? "+" : "") + juce::String(v) + " dB";
}
juce::String levelText(const PluginSampling& s, int v) {   // [MAN] p. 110: minus infinity to 0 dB
    if (v == 0) return "-inf dB";
    return s.knowsLevels() ? juce::String(s.decibels(v), 1) + " dB" : juce::String(v);
}
juce::String preTriggerText(const PluginSampling&, int v) {
    return juce::String(v * PluginSampling::kPreTriggerMs) + " ms";
}
juce::String numberText(const PluginSampling&, int v) {
    return juce::String(v);
}
juce::String toneText(const PluginSampling&, int v) {
    return Setting::signedText(v);
}
juce::String unitText(const PluginSampling&, int v) {
    return "/" + juce::String(2 << v);
}
juce::String beatText(const PluginSampling& s, int v) {   // the signature: "4/4"
    return juce::String(v) + unitText(s, s.get(PluginSampling::kUnit));
}

// Their knobs, from the left
using DialDef = SamplingRows::DialDef;
constexpr std::array<DialDef, 3> kSetDials { {
    { "Pre Gain", PluginSampling::kPreGain, gainText, nullptr },
    { "Trigger Level", PluginSampling::kLevel, levelText, byLevel },
    { "Pre Trigger", PluginSampling::kPreTrigger, preTriggerText, nullptr },
} };
// [MAN] pp. 110-111.  The type's alone shown, so the compressor's and the limiter's share their places
constexpr std::array<DialDef, 10> kPreEffectDials { {
    { "Sustain", PluginSampling::kCompSustain, numberText, compresses, true },
    { "Attack", PluginSampling::kCompAttack, numberText, compresses, true },
    { "Tone", PluginSampling::kCompTone, toneText, compresses, true },
    { "Level", PluginSampling::kCompLevel, gainText, compresses, true },
    { "Threshold", PluginSampling::kLimitThreshold, gainText, limits, true },
    { "Release", PluginSampling::kLimitRelease, numberText, limits, true },
    { "Tone", PluginSampling::kLimitTone, toneText, limits, true },
    { "Level", PluginSampling::kLimitLevel, gainText, limits, true },
    { "NS Thresh", PluginSampling::kNoiseThreshold, gainText, suppresses, true },
    { "NS Release", PluginSampling::kNoiseRelease, numberText, suppresses, true },
} };
constexpr std::array<DialDef, 3> kClickDials { {
    { "Beat", PluginSampling::kBeats, beatText, clicks },
    { "Beat Unit", PluginSampling::kUnit, unitText, clicks },

    { "Level", PluginSampling::kClickLevel, numberText, clicks },
} };
const std::array<SamplingCard, kSamplingCards> kCards { {
    { "SETTINGS", PluginSampling::kType, kSetSwitches, kSetDials },
    { "PRE-EFFECT", PluginSampling::kPreEffect, kPreEffectSwitches, kPreEffectDials },
    { "METRONOME", PluginSampling::kMetronome, kClickSwitches, kClickDials },
} };
}

const std::array<SamplingCard, kSamplingCards>& samplingCards() {
    return kCards;
}
