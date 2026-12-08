#pragma once
#include "../Source/PluginProcessor.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/XtSynthKnobText.h"   // a knob group from a settings text, as PluginTest's TEST_SBF reads one (v674)
#include <cstdio>
#include <map>

// A parameter set to a value in its own range, as a host sets one: the tests' one way to move a control.
inline void setParam(VSynthEmuProcessor& p, const juce::String& id, float value) {
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(value));
}

// A parameter's value in its own range, as setParam takes it (v690: a check's set-up to put back after)
inline float paramValue(VSynthEmuProcessor& p, const juce::String& id) {
    auto* prm = p.apvts.getParameter(id);
    return prm->convertFrom0to1(prm->getValue());
}

// The Effects switch off, as every processor started with it before v687 made it on by default: for a check of the
// sound round the chip (against XtSynth or the VC-2's part driven directly, which have none)
inline void effectsOff(VSynthEmuProcessor& p) {
    setParam(p, "fxOn", 0.0f);
}

// A processor's ROM given with the Effects switch off first, so the chip never starts.  False if the ROM is refused,
// its status said on stderr
[[nodiscard]] inline bool romWithoutEffects(VSynthEmuProcessor& p, const juce::File& rom) {
    effectsOff(p);
    if (p.setRomFile(rom))
        return true;
    std::fprintf(stderr, "ROM rejected: %s\n", p.getStatusText().toRawUTF8());
    return false;
}

// The parameters' values by ID: the VC-2 mode's (v451, by their IDs' prefix), or the V-Synth's
inline std::map<juce::String, float> parameterValues(VSynthEmuProcessor& p, bool vc2) {
    std::map<juce::String, float> out;
    for (auto* base : p.getParameters()) {
        auto* r = dynamic_cast<juce::RangedAudioParameter*>(base);
        if (r && r->paramID.startsWith(kVc2ParamPrefix) == vc2) out[r->paramID] = r->convertFrom0to1(r->getValue());
    }
    return out;
}
