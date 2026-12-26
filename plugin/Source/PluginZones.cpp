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

// A session's waves of the zones the panel left ("zoneWaves", v683): a line each, its zone, its OSC, its file's path
// and, from v737, its key, tempo and loop
PluginZoneFiles keptFilesOf(const juce::ValueTree& state) {
    PluginZoneFiles kept;
    for (const juce::String& line : juce::StringArray::fromLines(state.getProperty("zoneWaves").toString())) {
        const juce::StringArray part = juce::StringArray::fromTokens(line, "\t", "");
        if (part.size() < 2) continue;
        const int zone = part[0].getIntValue(), osc = part[1].getIntValue();
        if (zone < 0 || zone >= kKitZones || osc < 0 || osc > 1) continue;
        const juce::File file = part.size() > 2 && part[2].isNotEmpty() ? juce::File(part[2]) : juce::File();
        kept[{ zone, osc }] = { file, PluginWaveSet::read(part, 3) };
    }
    return kept;
}

// What a load reads one patch's zones by: the patch's slot in a kit (0 for a patch alone) and store, the panel's number,
// and the files the panel left
struct SlotLoad {
    int slot;
    const std::vector<uint8_t>& store;
    int panel;
    const PluginZoneFiles& kept;
};

// Each zone's waves of the patch, its settings in `part`, for the encodes to come, the panel's left to the processor;
// what isn't here in `notes`, for a zone the patch's splits reach
void takeSlot(const SlotLoad& of, XtZoneSet& part, PluginZoneWaves& waves, PluginZoneModel& m,
              juce::StringArray& notes) {
    const int zones = xtPatchZones(of.store);
    for (int z = 0; z < kXtZones; ++z) {
        const int number = of.slot * kXtZones + z;
        for (int k = 0; k < 2 && number != of.panel; ++k) {
            XtSynth::OscControls& o = k ? part.ctl[z].osc2 : static_cast<XtSynth::OscControls&>(part.ctl[z]);
            PluginZoneWave& r = m.wave[(size_t)number][(size_t)k];
            ZoneWaveOf wave { number, k, part.number[z][k], std::nullopt };
            if (const auto left = of.kept.find({ number, k }); left != of.kept.end()) {
                r.kept = true;
                r.file = left->second.file;
                wave.kept = r.file;
                wave.own = !left->second.set;   // a session from before v737 doesn't say: the wave's own
                if (left->second.set) left->second.set->onto(o);
            }
            if (const auto file = waves.take(wave, o, z < zones ? &notes : nullptr)) r.file = *file;
        }
    }
}

} // namespace

void keepZoneWaves(juce::ValueTree& state, const PluginZoneModel& m, const XtSynth::Zones& set) {
    juce::StringArray lines;
    for (int z = 0; z < kKitZones; ++z)
        for (int k = 0; k < 2; ++k) {
            const PluginZoneWave& w = m.wave[(size_t)z][(size_t)k];
            if (!w.kept || z == m.panel.load()) continue;
            const XtSynth::Controls& c = set.set(z / kXtZones).ctl[z % kXtZones];
            const auto its = PluginWaveSet::of(k ? c.osc2 : static_cast<const XtSynth::OscControls&>(c));
            lines.add(juce::String(z) + "\t" + juce::String(k) + "\t" + w.file.getFullPathName() + "\t" + its.cells());
        }
    state.setProperty("zoneWaves", lines.joinIntoString("\n"), nullptr);
}

juce::StringArray zonePlaysOf(const XtZoneSet& set, int panel, const std::vector<uint8_t>& store,
                              const PluginZonesHere& here) {
    juce::StringArray plays;
    for (int z = 0; z < kXtZones; ++z)
        plays.add(z == panel ? juce::String() : playsOf(set.ctl[z], store, z, here[(size_t)z]));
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
        const PluginKit kit = kitFromState(p.apvts.state);
        const bool zone = panel >= 0 && panel < (kit.number != 0 ? kKitZones : kXtZones);
        if (!zone) notes.add("the session's panel zone " + juce::String(panel) + ", not a zone: zone 1");
        loadZones(p, store, juce::File(p.apvts.state.getProperty("patchWaves").toString()), zone ? panel : 0, notes,
                  kit, keptFilesOf(p.apvts.state));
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
// (`kept`, a session's) plays its kept file on the store's settings, and the key, tempo and loop kept with it.  v732: a Rhythm
// Kit's other four patches go with them, their waves encoded in the same job (PluginZoneWaves.h); v733: a session's
// panel on any of the five.
void PluginZonePanel::loadZones(VSynthEmuProcessor& p, const std::vector<uint8_t>& store, const juce::File& waveFolder,
                                int panel, juce::StringArray& notes, const PluginKit& kit,
                                const PluginZoneFiles& kept) {
    PluginZoneModel& m = p.zones_;
    const int gen = ++m.gen;
    const int slot = panel / kXtZones, slots = kit.number != 0 ? kXtKitSlots : 1;
    const auto storeOf = [&](int s) -> const std::vector<uint8_t>& {
        return s > 0 ? kit.stores[(size_t)s - 1] : store;
    };
    const int zones = xtPatchZones(storeOf(slot));
    m.zones.store(zones);
    m.panel.store(panel);
    p.apvts.state.setProperty("patchStore", juce::Base64::toBase64(store.data(), store.size()), nullptr);
    p.apvts.state.setProperty("patchWaves", waveFolder.getFullPathName(), nullptr);
    p.apvts.state.setProperty("panelZone", panel, nullptr);
    if (zones > 1)
        notes.add(juce::String(zones) + " zones, zone " + juce::String(panel % kXtZones + 1) + " on the panel");
    kitToState(p.apvts.state, kit);
    const XtSynth::Controls base = p.xtControls();
    auto set = std::make_shared<XtSynth::Zones>();
    const auto parts = slots > 1 ? std::make_shared<XtKitParts>() : nullptr;
    const auto partOf = [&](int s) -> XtZoneSet& { return s > 0 ? parts->part[s - 1] : *set; };
    set->panel = panel;
    for (auto& zone : m.wave)
        for (PluginZoneWave& w : zone) w = PluginZoneWave {};
    PluginZoneWaves waves(waveFolder);
    for (int s = 0; s < slots; ++s) {
        XtZoneSet& part = partOf(s);
        const std::vector<uint8_t>& its = storeOf(s);
        xtPatchZoneSet(its, base, part);
        part.ctl[0] = xtPatchControls(its, 0, base);   // zone 1, which xtPatchZoneSet leaves out
        for (int k = 0; k < 2; ++k) part.number[0][k] = xtPatchWaveNumber(its, 0, k);
        takeSlot({ s, its, panel, kept }, part, waves, m, notes);
    }
    set->kit = parts;   // v732
    PluginZonesHere here {};
    for (int z = 0; z < kXtZones; ++z)
        for (int k = 0; k < 2; ++k) here[(size_t)z][(size_t)k] = waves.taken(slot * kXtZones + z, k);
    keepZoneWaves(p.apvts.state, m, *set);
    setPlays(p, zonePlaysOf(partOf(slot), panel % kXtZones, storeOf(slot), here));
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
