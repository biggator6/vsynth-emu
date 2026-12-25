// What a zone switch puts on the panel (PluginZonePanel.h), its steps as v683 made them, out of PluginZonePanel.cpp in
// v736 for PATCH Copy (PluginPatchCopy.h), which puts a part of another zone there: a zone's values onto the
// parameters, and an OSC's wave, already encoded, off the panel and onto it.
#include "PluginParamIds.h"
#include "PluginPatchFiles.h"
#include "PluginPatchParts.h"
#include "PluginPatchSave.h"
#include "PluginProcessor.h"
#include "PluginZonePanel.h"

namespace {

float paramValue(const VSynthEmuProcessor& p, const juce::String& id) {
    return p.apvts.getRawParameterValue(id)->load();
}

void setParamValue(VSynthEmuProcessor& p, const juce::String& id, float value) {
    if (auto* prm = p.apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1(value));
}

// A zone's wave from its file, as a patch's load reads the panel's (takeWave): for a zone never on the panel
void readInto(PluginZoneWave& r) {
    XtWaveFile wave;
    if (!(r.file.existsAsFile() && readVSynthWave(r.file, wave))) return;
    r.buffer = waveAudio(wave);
    r.rate = 44100.0;
    r.bits = 16;
    r.ownType = wave.encodeType;
    r.own = std::move(wave);
    r.own.pcm.clear();
    r.isOwn = true;
}

} // namespace

void PluginZonePanel::controlsOnto(VSynthEmuProcessor& p, const XtSynth::Controls& c) {
    p.writeOscControls(c);
    p.writeCosmControls(c);
    p.writeToneControls(c);
    p.writeOsc2Controls(c);
    p.writeZoneControls(c);   // v733: another patch's splits
}

PluginZoneWave PluginZonePanel::waveOf(VSynthEmuProcessor& p, int osc) {
    PluginZoneWave r;
    r.encodeType = juce::roundToInt(paramValue(p, Params::oscId(osc, Params::kEncodeType)));
    r.encodeDepth = juce::roundToInt(paramValue(p, Params::oscId(osc, Params::kEncodeDepth)));
    r.file = oscWaveFile(p, osc);
    const juce::ScopedLock lock(p.bufferLock_);
    const PluginLoadedWave& w = p.wave_[osc];
    r.rate = w.rate;
    r.bits = w.bits;
    r.ownType = w.ownType;
    r.isOwn = w.isOwn;
    r.own = w.own;
    r.edit = w.edit;
    return r;
}

void PluginZonePanel::waveOnto(VSynthEmuProcessor& p, int osc, PluginZoneWave& r,
                               const std::shared_ptr<const XtEncoded>& e) {
    if (r.buffer.getNumSamples() == 0) readInto(r);
    setParamValue(p, Params::oscId(osc, Params::kEncodeType), (float)r.encodeType);
    setParamValue(p, Params::oscId(osc, Params::kEncodeDepth), (float)r.encodeDepth);
    const bool has = r.buffer.getNumSamples() > 0;
    std::vector<std::vector<float>> chans;
    for (int ch = 0; ch < std::min(2, r.buffer.getNumChannels()); ++ch)
        chans.emplace_back(r.buffer.getReadPointer(ch), r.buffer.getReadPointer(ch) + r.buffer.getNumSamples());
    PluginLoadedWave& w = p.wave_[osc];
    {
        const juce::ScopedLock lock(p.bufferLock_);
        w.buffer = std::move(r.buffer);
        w.rate = r.rate;
        w.bits = r.bits;
        w.ownType = r.ownType;
        w.isOwn = r.isOwn;
        w.own = std::move(r.own);
        w.edit = r.edit;
        w.encoded = e;
        w.loaded.store(has);
    }
    w.supersede();   // an encode under way comes to nothing (v706: none runs here, as busy refuses a switch)
    w.name = has ? r.file.getFileName() : juce::String();
    p.apvts.state.setProperty(osc ? "loadedFilePath2" : "loadedFilePath",
                              has ? r.file.getFullPathName() : juce::String(), nullptr);
    p.publishWaveView(osc, chans, w.rate, e ? e->frames : -1);
    PluginWaveEdits::learnSpan(p, osc);   // v699: a learnt Start Offset over the zone's wave
}

PluginWaveTaken PluginZonePanel::taken(VSynthEmuProcessor& p, int number, int osc) {
    XtSynth::Controls now = p.xtControls();
    if (number == p.zones_.panel.load()) {
        PluginWaveTaken t { waveOf(p, osc), nullptr, oscSettings(now, osc) };
        const juce::ScopedLock lock(p.bufferLock_);
        const PluginLoadedWave& w = p.wave_[osc];
        if (!w.loaded.load()) return t;
        t.wave.buffer = w.buffer;
        t.encoded = w.encoded;
        return t;
    }
    PluginWaveTaken t { p.zones_.wave[(size_t)number][(size_t)osc], nullptr, {} };
    if (const auto last = sent(p)) {
        const XtZoneSet& set = last->set(number / kXtZones);
        t.encoded = set.wave[number % kXtZones][osc];
        now = set.ctl[number % kXtZones];
        t.osc = oscSettings(now, osc);
    }
    return t;
}

void PluginZonePanel::put(VSynthEmuProcessor& p, const XtSynth::Controls& c,
                          std::array<std::optional<PluginWaveTaken>, 2> waves) {
    p.zones_.switching.store(true);
    controlsOnto(p, c);
    for (int k = 0; k < 2; ++k) {
        std::optional<PluginWaveTaken>& t = waves[(size_t)k];
        if (!t) continue;
        waveOnto(p, k, t->wave, t->encoded);
        p.synth_.setSample(t->encoded, k);
    }
    p.zones_.switching.store(false);
}
