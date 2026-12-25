// The zones' plugin side (v195): the sixteen Range Upper keys that split the keyboard as host parameters, appended after
// every other so a host's list keeps its places, read into XtSynth's controls each block and written back from a patch's;
// and a patch's zones but the panel's, which notes on them play (loadZones, moved from PluginProcessor.cpp as it stood;
// the zone panel's from v683, PluginZonePanel.h, every zone but the one the parameters show).
#include "PluginProcessor.h"
#include "PluginParamIds.h"
#include "PluginPatchFiles.h"
#include "PluginSetting.h"
#include "PluginZoneWaves.h"
#include "XtPatch.h"
#include <algorithm>
#include <array>

namespace {

// Each zone's Range Upper key by the XT's IDs 0x124…0x133: its name [FW 0x89790338], 0…127 and 127 [FW 0x897a167c], and
// the number as its text, as the firmware's routine gives it [FW 0x89461a70] and the manual says ("the top note number")
constexpr int kUpperLo = 0, kUpperHi = 127, kUpperDefault = 127;

// Each one's ID as the audio thread asks for it, made once at load and not each block
const std::array<juce::String, kXtZones> kZoneIds = [] {
    std::array<juce::String, kXtZones> ids;
    for (int z = 0; z < kXtZones; ++z) ids[(size_t)z] = Params::zoneUpperId(z);
    return ids;
}();

// What a zone plays, for the editor's Zones card: each OSC switched on, ANALOG or its wave by number, a wave the project's
// folder doesn't have said so; with neither on, why it is silent
juce::String playsOf(const XtSynth::Controls& c, const std::vector<uint8_t>& store, int z,
                     const std::array<bool, 2>& here) {
    juce::StringArray what;
    for (int k = 0; k < 2; ++k) {
        const XtSynth::OscControls& o = k ? c.osc2 : static_cast<const XtSynth::OscControls&>(c);
        const int number = xtPatchWaveNumber(store, z, k);
        if (o.on && o.oscType == 0) what.add("analog");
        if (o.on && o.oscType == 1) what.add("wave " + juce::String(number) + (here[(size_t)k] ? "" : " not here"));
    }
    return what.isEmpty() ? juce::String("OSCs off, silent") : what.joinIntoString(", ");
}

// A session's waves of the zones the panel left ("zoneWaves", v683): a line each, its zone, its OSC and its file's path
PluginZoneFiles keptFilesOf(const juce::ValueTree& state) {
    PluginZoneFiles kept;
    for (const juce::String& line : juce::StringArray::fromLines(state.getProperty("zoneWaves").toString())) {
        const juce::StringArray part = juce::StringArray::fromTokens(line, "\t", "");
        if (part.size() < 2) continue;
        const int zone = part[0].getIntValue(), osc = part[1].getIntValue();
        if (zone < 0 || zone >= kXtZones || osc < 0 || osc > 1) continue;
        kept[{ zone, osc }] = part.size() > 2 && part[2].isNotEmpty() ? juce::File(part[2]) : juce::File();
    }
    return kept;
}

} // namespace

void keepZoneWaves(juce::ValueTree& state, const PluginZoneModel& m) {
    juce::StringArray lines;
    for (int z = 0; z < kXtZones; ++z)
        for (int k = 0; k < 2; ++k) {
            const PluginZoneWave& w = m.wave[(size_t)z][(size_t)k];
            if (!w.kept || z == m.panel.load()) continue;
            lines.add(juce::String(z) + "\t" + juce::String(k) + "\t" + w.file.getFullPathName());
        }
    state.setProperty("zoneWaves", lines.joinIntoString("\n"), nullptr);
}

juce::StringArray zonePlaysOf(const XtSynth::Zones& set, const std::vector<uint8_t>& store,
                              const PluginZonesHere& here) {
    juce::StringArray plays;
    for (int z = 0; z < kXtZones; ++z)
        plays.add(z == set.panel ? juce::String() : playsOf(set.ctl[z], store, z, here[(size_t)z]));
    return plays;
}

int currentZoneOf(const std::vector<uint8_t>& store) {
    return xtPatchValue(store, kCurrentZoneId);   // 4 bits: every value a zone [FW 0x897a167c]
}

// In the state, a line a zone, so the editor hears it change; message thread
juce::StringArray VSynthEmuProcessor::zonePlays() const {
    return juce::StringArray::fromLines(apvts.state.getProperty("zonePlays").toString());
}

void PluginZonePanel::setPlays(VSynthEmuProcessor& p, const juce::StringArray& plays) {
    p.apvts.state.setProperty("zonePlays", plays.joinIntoString("\n"), nullptr);
}

// The store a session kept of its patch (loadZones), empty for none
std::vector<uint8_t> VSynthEmuProcessor::keptStore() const {
    juce::MemoryOutputStream bytes;
    const juce::String kept = apvts.state.getProperty("patchStore").toString();
    if (kept.isEmpty() || !juce::Base64::convertFromBase64(bytes, kept)) return {};
    const auto* b = static_cast<const uint8_t*>(bytes.getData());
    return { b, b + bytes.getDataSize() };
}

// A patch's zones, from the store it kept, their waves from its folder; what isn't there goes in `notes`.  A session
// from before v195 has no splits among its parameters (`hadSplits` false): its patch's, from that store, or none.  The
// panel on the session's zone, zone 1 for one from before v683.
void PluginZonePanel::restoreZones(VSynthEmuProcessor& p, juce::StringArray& notes, bool hadSplits) {
    const std::vector<uint8_t> store = xtSynthRomReady() ? p.keptStore() : std::vector<uint8_t>();
    for (int z = 0; z < kXtZones && !hadSplits; ++z)
        p.set(kZoneIds[(size_t)z], (float)(store.empty() ? kUpperDefault : xtPatchValue(store, 0x124 + z)));
    if (!store.empty()) {
        const int panel = p.apvts.state.getProperty("panelZone", 0);
        const bool zone = panel >= 0 && panel < kXtZones;
        if (!zone) notes.add("the session's panel zone " + juce::String(panel) + ", not a zone: zone 1");
        loadZones(p, store, juce::File(p.apvts.state.getProperty("patchWaves").toString()), zone ? panel : 0, notes,
                  kitFromState(p.apvts.state), keptFilesOf(p.apvts.state));
        return;
    }
    PluginZoneModel& m = p.zones_;
    ++m.gen;
    m.zones.store(1);
    m.panel.store(0);
    m.ready.store(true);
    m.moves.store(0);   // a null set says no count back (zonesTaken 0), so the hold waits for none
    setPlays(p, {});
    {
        const std::lock_guard<std::mutex> g(m.lock);
        m.posted.reset();
    }
    p.synth_.setZones(nullptr);
}

void VSynthEmuProcessor::addZoneParams(ParamList& params) {
    for (int z = 0; z < kXtZones; ++z) {
        const juce::String name = "Zone " + juce::String(z + 1) + " Range Upper";
        const Setting::Spec s { kZoneIds[(size_t)z], name, Setting::Kind::Number, kUpperLo, kUpperHi, kUpperDefault, {},
                                Setting::kPlain };
        params.push_back(Setting::paramOf(s));
    }
}

void VSynthEmuProcessor::readZoneControls(XtSynth::Controls& c, ControlReads::Run& r) const {
    for (int z = 0; z < kXtZones; ++z) c.zoneUpper[z] = r.knob(kZoneIds[(size_t)z]);   // by the run (v664)
}

void VSynthEmuProcessor::writeZoneControls(const XtSynth::Controls& c) {
    for (int z = 0; z < kXtZones; ++z) set(kZoneIds[(size_t)z], (float)c.zoneUpper[z]);
}

void PluginZonePanel::post(VSynthEmuProcessor& p, std::shared_ptr<XtSynth::Zones> set) {
    PluginZoneModel& m = p.zones_;
    if (!set->move) set->gen = m.moves.load();   // so a set that isn't a switch holds no controls back
    const std::lock_guard<std::mutex> g(m.lock);
    m.posted = set;
    p.synth_.setZones(std::move(set));
}

// The patch's zones but the panel's (the user's decision, 2026-11-05: the patch's data, not the parameters; v683: every
// zone but the one they show).  Their settings go to the synth at once, analog OSCs and all, then again with their waves
// once the pool has encoded them: each wave once, as its own type, its own tuning and loop on it.  Every zone of every
// patch (v195): one past the patch's own splits plays when a split moves to it, as on the XT, so the store is kept for a
// patch of one zone too; what isn't here is noted only for a zone the patch's splits reach.  A zone the panel left
// (`kept`, a session's) plays its kept file on the store's settings, which hold what the panel gave it.  v732: a Rhythm
// Kit's other four patches go with them, their waves encoded in the same job (PluginZoneWaves.h).
void PluginZonePanel::loadZones(VSynthEmuProcessor& p, const std::vector<uint8_t>& store, const juce::File& waveFolder,
                                int panel, juce::StringArray& notes, const PluginKit& kit,
                                const PluginZoneFiles& kept) {
    PluginZoneModel& m = p.zones_;
    const int gen = ++m.gen;
    const int zones = xtPatchZones(store);
    m.zones.store(zones);
    m.panel.store(panel);
    p.apvts.state.setProperty("patchStore", juce::Base64::toBase64(store.data(), store.size()), nullptr);
    p.apvts.state.setProperty("patchWaves", waveFolder.getFullPathName(), nullptr);
    p.apvts.state.setProperty("panelZone", panel, nullptr);
    if (zones > 1) notes.add(juce::String(zones) + " zones, zone " + juce::String(panel + 1) + " on the panel");
    kitToState(p.apvts.state, kit);
    const XtSynth::Controls base = p.xtControls();
    auto set = std::make_shared<XtSynth::Zones>();
    xtPatchZoneSet(store, base, *set);
    if (panel != 0) set->ctl[0] = xtPatchControls(store, 0, base);   // which xtPatchZoneSet leaves out
    for (int k = 0; k < 2 && panel != 0; ++k) set->number[0][k] = xtPatchWaveNumber(store, 0, k);
    set->panel = panel;
    for (auto& zone : m.wave)
        for (PluginZoneWave& w : zone) w = PluginZoneWave {};
    PluginZoneWaves waves(waveFolder);
    PluginZonesHere here {};
    for (int z = 0; z < kXtZones; ++z)
        for (int k = 0; k < 2 && z != panel; ++k) {
            XtSynth::OscControls& o = k ? set->ctl[z].osc2 : static_cast<XtSynth::OscControls&>(set->ctl[z]);
            PluginZoneWave& r = m.wave[(size_t)z][(size_t)k];
            ZoneWaveOf of { z, k, xtPatchWaveNumber(store, z, k), std::nullopt };
            if (const auto left = kept.find({ z, k }); left != kept.end()) {
                r.kept = true;
                r.file = left->second;
                of.kept = left->second;
            }
            const auto file = waves.take(of, o, z < zones ? &notes : nullptr);
            if (!file) continue;
            r.file = *file;
            here[(size_t)z][(size_t)k] = true;
        }
    set->kit = kitPartsOf(kit, base, waves, notes);   // v732
    keepZoneWaves(p.apvts.state, m);
    setPlays(p, zonePlaysOf(*set, store, here));
    post(p, set);
    p.xtActive_.store(true);
    m.ready.store(waves.empty());
    if (waves.empty()) return;
    p.addEncode([&p, &m, gen, set, waves = std::move(waves)](const std::atomic<bool>& stop) {
        const auto withWaves = waves.encoded(*set, [&] { return stop.load() || gen != m.gen.load(); });
        if (!withWaves) return;
        post(p, withWaves);
        m.ready.store(true);
    });
}
