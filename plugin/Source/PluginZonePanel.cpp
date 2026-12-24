// The switch between zones (PluginZonePanel.h, v683): the panel's values to the zone it leaves, the zone it goes to
// onto the parameters and the panel's OSCs, and a move to the synth, which keeps every note (XtZones::move, v682).
#include "PluginZonePanel.h"
#include "PluginParamIds.h"
#include "PluginPatchFiles.h"
#include "PluginPatchSave.h"
#include "PluginProcessor.h"
#include "XtFirmware.h"
#include "XtPatch.h"

namespace {

bool refused(juce::String* why, const juce::String& what) {
    if (why != nullptr) *why = what;
    return false;
}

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

PluginZonesHere hereOf(const XtSynth::Zones& set) {
    PluginZonesHere here {};
    for (int z = 0; z < kXtZones; ++z)
        for (int k = 0; k < 2; ++k) here[(size_t)z][(size_t)k] = set.wave[z][k] != nullptr;
    return here;
}

} // namespace

// The set sent last; with no patch, the default patch's zones as loadZones makes them
XtSynth::Zones PluginZonePanel::postedOr(VSynthEmuProcessor& p, const std::vector<uint8_t>& store) {
    {
        const std::lock_guard<std::mutex> g(p.zones_.lock);
        if (p.zones_.posted) return *p.zones_.posted;
    }
    XtSynth::Zones set;
    xtPatchZoneSet(store, p.xtControls(), set);
    set.panel = p.zones_.panel.load();
    return set;
}

// Zone `zone` as the panel leaves it: the parameters' values, the OSCs' encoded waves (as the synth plays them) and
// what the store can't hold of them
void PluginZonePanel::leave(VSynthEmuProcessor& p, XtSynth::Zones& set, int zone, const std::vector<uint8_t>& store) {
    set.ctl[zone] = p.xtControls();
    for (int k = 0; k < 2; ++k) {
        PluginZoneWave& r = p.zones_.wave[(size_t)zone][(size_t)k];
        r.encodeType = juce::roundToInt(paramValue(p, Params::oscId(k, Params::kEncodeType)));
        r.encodeDepth = juce::roundToInt(paramValue(p, Params::oscId(k, Params::kEncodeDepth)));
        r.file = oscWaveFile(p, k);
        r.kept = true;
        set.number[zone][k] = xtPatchWaveNumber(store, zone, k);
        const juce::ScopedLock lock(p.bufferLock_);
        PluginLoadedWave& w = p.wave_[k];
        set.wave[zone][k] = w.loaded.load() ? w.encoded : nullptr;
        r.buffer = std::move(w.buffer);
        r.rate = w.rate;
        r.bits = w.bits;
        r.ownType = w.ownType;
        r.isOwn = w.isOwn;
        r.own = w.own;
        r.edit = w.edit;
    }
}

// Zone `zone` onto the panel: its own blocks on the common `left` gave, to the parameters (only those that differ move);
// its Encode Type and Depth, with no encode; its waves, encoded as the set has them, onto the OSCs
void PluginZonePanel::arrive(VSynthEmuProcessor& p, const XtSynth::Zones& set, int zone,
                             const XtSynth::Controls& left) {
    const XtSynth::Controls c = xtZoneOnCommon(set.ctl[zone], left);
    p.writeOscControls(c);
    p.writeCosmControls(c);
    p.writeToneControls(c);
    p.writeOsc2Controls(c);
    for (int k = 0; k < 2; ++k) {
        PluginZoneWave& r = p.zones_.wave[(size_t)zone][(size_t)k];
        if (r.buffer.getNumSamples() == 0) readInto(r);
        setParamValue(p, Params::oscId(k, Params::kEncodeType), (float)r.encodeType);
        setParamValue(p, Params::oscId(k, Params::kEncodeDepth), (float)r.encodeDepth);
        const bool has = r.buffer.getNumSamples() > 0;
        std::vector<std::vector<float>> chans;
        for (int ch = 0; ch < std::min(2, r.buffer.getNumChannels()); ++ch)
            chans.emplace_back(r.buffer.getReadPointer(ch), r.buffer.getReadPointer(ch) + r.buffer.getNumSamples());
        PluginLoadedWave& w = p.wave_[k];
        {
            const juce::ScopedLock lock(p.bufferLock_);
            w.buffer = std::move(r.buffer);
            w.rate = r.rate;
            w.bits = r.bits;
            w.ownType = r.ownType;
            w.isOwn = r.isOwn;
            w.own = std::move(r.own);
            w.edit = r.edit;
            w.encoded = set.wave[zone][k];
            w.loaded.store(has);
        }
        w.supersede();   // an encode under way comes to nothing (v706: none runs here, as busy refuses a switch)
        w.name = has ? r.file.getFileName() : juce::String();
        p.apvts.state.setProperty(k ? "loadedFilePath2" : "loadedFilePath",
                                  has ? r.file.getFullPathName() : juce::String(), nullptr);
        const long frames = set.wave[zone][k] ? set.wave[zone][k]->frames : -1;
        p.publishWaveView(k, chans, w.rate, frames);
        PluginWaveEdits::learnSpan(p, k);   // v699: a learnt Start Offset over the zone's wave
        r = PluginZoneWave {};   // the panel's now: the processor's own wave holds it
    }
    p.playbackPos_ = -1;   // the file played without the firmware, from its start
    p.activeVoices_ = 0;
}

juce::File PluginZonePanel::keptWave(const VSynthEmuProcessor& p, int zone, int osc) {
    const PluginZoneWave& w = p.zones_.wave[(size_t)zone][(size_t)osc];
    return zone != p.zones_.panel.load() && w.kept ? w.file : juce::File();
}

std::optional<PluginPlayedWave> PluginZonePanel::played(VSynthEmuProcessor& p, int zone, int osc) {
    const PluginZoneWave& kept = p.zones_.wave[(size_t)zone][(size_t)osc];
    if (keptWave(p, zone, osc) == juce::File()) return std::nullopt;
    PluginPlayedWave w;
    {
        const std::scoped_lock lock(p.zones_.lock);
        const auto& set = p.zones_.posted;
        if (!set || !set->wave[zone][osc]) return std::nullopt;
        w.encoded = set->wave[zone][osc];
        const XtSynth::OscControls& o = osc ? set->ctl[zone].osc2 : set->ctl[zone];
        w.loopStart = o.loopStart;
        w.loopEnd = o.loopEnd;
        w.originalKey = o.rootKey;   // v730
        w.tempo = o.origTempo;
        w.loopMode = o.loopMode;
    }
    w.file = kept.file;
    w.edit = kept.edit;
    w.frames = w.encoded->frames;
    w.ownType = kept.ownType;
    w.depth = kept.encodeDepth;
    w.audio = kept.buffer;
    w.rate = kept.rate;
    w.bits = kept.bits;
    return w;
}

bool PluginZonePanel::busy(const VSynthEmuProcessor& p) {
    return !p.zones_.ready.load() || p.encodePool_.getNumJobs() > 0;
}

bool PluginZonePanel::select(VSynthEmuProcessor& p, int zone, juce::String* why) {
    PluginZoneModel& m = p.zones_;
    const int was = m.panel.load();
    if (zone < 0 || zone >= kXtZones) return refused(why, "no zone " + juce::String(zone + 1));
    if (zone == was) return true;
    if (!xtSynthRomReady()) return refused(why, "a zone needs the firmware image");
    p.handleUpdateNowIfNeeded();   // an Encode Type or Depth change still waiting for the message loop, acted on first
    if (busy(p)) return refused(why, kZoneSwitchBusy);
    std::vector<uint8_t> store = p.keptStore();
    const uint8_t none = 0;   // with no patch loaded, the firmware's default patch, as a save makes it
    if (store.empty() && !xtFwPatchStore(&none, 0, store)) return refused(why, "the firmware's default patch failed");
    p.midi_.edits.flush();   // a MIDI edit lands on the zone it was made on
    auto set = std::make_shared<XtSynth::Zones>(postedOr(p, store));
    std::string err;
    if (!panelIntoStore(p, store, was, zone, &err)) return refused(why, juce::String(err));
    leave(p, *set, was, store);
    p.apvts.state.setProperty("patchStore", juce::Base64::toBase64(store.data(), store.size()), nullptr);
    const uint32_t gen = ++m.moves;   // before the parameters move: processBlock holds them from here
    m.switching.store(true);
    arrive(p, *set, zone, set->ctl[was]);
    m.switching.store(false);
    p.midi_.edits.flush();
    set->ctl[zone] = p.xtControls();
    set->panel = zone;
    set->move = true;
    set->gen = gen;
    m.panel.store(zone);
    p.apvts.state.setProperty("panelZone", zone, nullptr);
    keepZoneWaves(p.apvts.state, m);
    setPlays(p, zonePlaysOf(*set, store, hereOf(*set)));
    post(p, set);
    return true;
}
