// What a session keeps of the waves of the zones the panel left (v737; HARDWARE_FIRMWARE.md {#zone-session}): each OSC's
// Original Key, Original Tempo and loop.  On TestKits.h's project:
// - a patch, its zones each on the panel in turn, one's edited, and the panel then on a zone given others:
//   the session's every zone has the values it was left with, and sounds the same;
// - that session as one from before v737, its lines without them: each zone's are its wave's own, as a load has them;
// - a Rhythm Kit, a key of another octave edited the same way.
// Run by VSynthEmuArpPluginTest after PATCH Copy's, or alone (`VSynthEmuArpPluginTest rom zonesession`).
#include "KitPluginTest.h"
#include "TestKitKeys.h"
#include "../Source/PluginParamIds.h"

namespace {

// The values no patch holds, as OSC `osc`'s parameters
struct WaveSet {
    float key, tempo, mode, start, end;
    void onto(VSynthEmuProcessor& p, int osc) const {
        setParam(p, Params::oscId(osc, Params::kRootKey), key);
        setParam(p, Params::oscId(osc, Params::kOrigTempo), tempo);
        setParam(p, Params::oscId(osc, Params::kLoopMode), mode);
        setParam(p, Params::oscId(osc, Params::kLoopStart), start);
        setParam(p, Params::oscId(osc, Params::kLoopEnd), end);
    }
};
constexpr WaveSet kEdited { 65.0f, 98.7654f, 2.0f, 12.34567f, 76.54321f };
constexpr WaveSet kSecond { 71.0f, 87.5f, 1.0f, 8.5f, 91.25f };   // OSC 2's of the zone edited
constexpr WaveSet kPanels { 47.0f, 133.25f, 0.0f, 30.0f, 60.0f };   // the panel's, which a zone took before v737

void toZone(TestChecks& check, VSynthEmuProcessor& p, int zone) {
    const bool there = PluginZonePanel::select(p, zone) || (encodesDone(p) && PluginZonePanel::select(p, zone));
    check(there, "the panel on zone " + std::to_string(zone + 1));
}

juce::MemoryBlock sessionOf(VSynthEmuProcessor& p) {
    juce::MemoryBlock state;
    p.getStateInformation(state);
    return state;
}

// The session with its zoneWaves lines as v683 wrote them: the zone, the OSC and the file alone
juce::MemoryBlock withoutValues(const juce::MemoryBlock& state) {
    const auto xml = VSynthEmuProcessor::getXmlFromBinary(state.getData(), (int)state.getSize());
    juce::StringArray lines;
    for (const juce::String& line : juce::StringArray::fromLines(xml->getStringAttribute("zoneWaves"))) {
        juce::StringArray cells = juce::StringArray::fromTokens(line, "\t", "");
        cells.removeRange(3, cells.size());
        lines.add(cells.joinIntoString("\t"));
    }
    xml->setAttribute("zoneWaves", lines.joinIntoString("\n"));
    juce::MemoryBlock out;
    VSynthEmuProcessor::copyXmlToBinary(*xml, out);
    return out;
}

// The values shown, an analog OSC without a wave's, which it doesn't play
XtSynth::Controls heardOf(const VSynthEmuProcessor& p) {
    XtSynth::Controls c = p.currentControls();
    for (XtSynth::OscControls* o : { static_cast<XtSynth::OscControls*>(&c), &c.osc2 })
        if (o->oscType != 1) PluginWaveSet {}.onto(*o);
    return c;
}

void sameZones(TestChecks& check, VSynthEmuProcessor& p, VSynthEmuProcessor& as, int zones, const std::string& what) {
    for (int z = 0; z < zones; ++z) {
        toZone(check, p, z);
        toZone(check, as, z);
        check(heardOf(p) == heardOf(as), what + ": zone " + std::to_string(z + 1) + "'s values");
    }
}

void patchSessions(TestChecks& check, const juce::File& rom, const ProjectPatches& from) {
    constexpr int kPatch = 494, kLeft = 2;
    const auto loaded = [&] {
        Processor p = newProcessor(rom);
        check(p->loadPatch(patchNumbered(from, kPatch)) && encodesDone(*p), "the patch should load");
        toZone(check, *p, 0);
        return p;
    };
    const Processor p = loaded(), old = loaded(), untouched = loaded();   // the last's zones by its load alone
    const int zones = p->patchZones();
    check(zones > kLeft + 1, "a patch of zones");
    for (int z = 0; z < zones; ++z) {
        toZone(check, *p, z);
        toZone(check, *old, z);
        if (z != kLeft) continue;
        setParam(*p, Params::oscId(1, Params::kOscType), 1.0f);   // PCM: an analog OSC's aren't compared
        kEdited.onto(*p, 0);
        kSecond.onto(*p, 1);
    }
    for (const Processor* each : { &p, &old, &untouched }) {
        toZone(check, **each, 0);
        for (int osc = 0; osc < 2; ++osc) kPanels.onto(**each, osc);
    }
    const Processor again = restored(check, rom, sessionOf(*p));
    const Processor before = restored(check, rom, withoutValues(sessionOf(*old)));
    std::vector<int> keys;
    for (int z = 0; z < zones; ++z) keys.push_back(xtZoneKeys(p->currentControls().zoneUpper, z).lo);
    const std::vector<float> now = played(*p, keys), its = played(*again, keys);
    check(!silent(now) && now == its, "a session's zones should sound as left: " + parting(now, its));
    sameZones(check, *again, *p, zones, "a session");
    const std::vector<float> fresh = played(*untouched, keys), then = played(*before, keys);
    check(fresh == then, "a session from before v737 should sound as its patch: " + parting(fresh, then));
    sameZones(check, *before, *untouched, zones, "a session from before v737");
}

void kitSession(TestChecks& check, const juce::File& rom, const juce::File& work, const ProjectPatches& from) {
    constexpr int kSlot = 2;
    Kit k { check, rom, work, from, {} };
    for (size_t s = 0; s < k.stores.size(); ++s)
        k.stores[s] = xtPatchStoreOf(*fileBytesOf(patchNumbered(from, kitPatchNumber(kKit, (int)s))));
    const int key = waveKeyOf(k, kSlot);
    const Processor p = k.loaded();
    k.to(*p, key);
    kEdited.onto(*p, 0);
    k.to(*p, kFirstKey);
    kPanels.onto(*p, 0);
    const Processor again = restored(check, rom, sessionOf(*p));
    k.same(*p, *again, { key, kFirstKey }, "a kit's session");
    k.to(*p, key);
    k.to(*again, key);
    check(p->currentControls() == again->currentControls(), "a kit's session: its key's values");
}

} // namespace

int zoneSessionTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "zone session" };
    const Processor romIn = newProcessor(rom);   // whose tables a patch's wave numbers are read by
    const ProjectPatches from = projectAt(writeKitProject(rom, work.getChildFile("Sessions.prj")), "p00");
    patchSessions(check, rom, from);
    kitSession(check, rom, work, from);
    return check.summary();
}
