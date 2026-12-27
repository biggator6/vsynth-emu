// A Rhythm Kit's keys edited through the processor (v733; HARDWARE_FIRMWARE.md {#kit-panel}), on TestKits.h's R01.
// - its keys: 61, each on the zone its patch's splits give it, their amounts the patches' own; none outside, none with
//   no kit;
// - the panel to a key of another patch: that patch's values on the parameters, what a kit shares as it was, and every
//   octave sounding bit for bit as with no switch, a note held under it too;
// - an edit of a zone, of a patch's common and of its wave, each kept through a switch away and back and a session, no
//   other octave's sound moved;
// - two keys that play one zone, the one selected kept;
// - what a kit shares edited from any key, and saved in the first patch alone, whose zones the panel never touched, nor
//   a project's save (KitProjectTest.cpp).
// Run by VSynthEmuArpPluginTest after the kit's load, or alone (`VSynthEmuArpPluginTest rom kitkeys`).
#include "KitPluginTest.h"
#include "TestKitKeys.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginPatchSave.h"

namespace {

constexpr int kTempoId = 0x11d, kCoarseId = 0x110, kLevelId = 0x29a;   // [FW] Patch Tempo; Coarse Tune; TVA Level

void keysOf(const Kit& k) {
    const Processor none = newProcessor(k.rom), p = k.loaded();
    k.check(PluginKitKeys::all(*none).empty() && !PluginKitKeys::current(*none), "a patch alone has no kit's keys");
    juce::String why;
    k.check(!PluginKitKeys::select(*none, kFirstKey, &why) && why.isNotEmpty(), "nor a key to select");
    const std::vector<KitKey> keys = PluginKitKeys::all(*p);
    k.check(keys.size() == 61, "a kit has 61 keys");
    int wrong = 0;
    for (int slot = 0; slot < kXtKitSlots; ++slot)
        for (int key : octaveOf(slot)) {
            const int zone = zoneOf(k, slot, key);
            const XtSynth::Controls c = xtPatchControls(k.stores[(size_t)slot], zone, XtSynth::Controls {});
            const std::array<int, 5> amount { c.tvaLevel, c.tvaPan, c.mfxSend, c.chorusSend, c.reverbSend };
            const KitKey its { slot * kXtZones + zone, c.on || c.osc2.on, amount };
            wrong += !(keys[(size_t)(key - kFirstKey)] == its);
        }
    k.check(wrong == 0, std::to_string(wrong) + " of the keys aren't their patches' zones and amounts");
    for (int key : { kFirstKey - 1, kLastKey + 1 }) {
        const bool taken = PluginKitKeys::select(*p, key, &why);
        k.check(!taken && why.contains("no key " + juce::String(key)), "a key outside the kit should be refused as one: "
                + why.toStdString());
    }
}

// The split over a key of patch `slot` moved up a key, so that the next plays its zone too
void oneZoneTwoKeys(const Kit& k, int slot) {
    const Processor p = k.loaded();
    const int key = waveKeyOf(k, slot);
    k.to(*p, key);
    const int zone = p->panelNumber(), next = key + 1 + kOctave * p->currentControls().octave;
    setParam(*p, Params::zoneUpperId(p->panelZone()), static_cast<float>(next));
    k.to(*p, key + 1);
    k.check(p->panelNumber() == zone, "two keys on one zone");
}

// `c` with its waves' own keys and loops `from`'s, which a store doesn't hold
XtSynth::Controls withWavesOf(XtSynth::Controls c, const XtSynth::Controls& from) {
    const auto put = [](XtSynth::OscControls& o, const XtSynth::OscControls& has) {
        o.rootKey = has.rootKey;
        o.origTempo = has.origTempo;
        o.loopStart = has.loopStart;
        o.loopEnd = has.loopEnd;
        o.loopMode = has.loopMode;
        o.loop = has.loop;
    };
    put(c, from);
    put(c.osc2, from.osc2);
    return c;
}

// The parameters on a key of each other patch, and the sound with the panel there
void panelOnEach(const Kit& k) {
    for (int slot = 1; slot < kXtKitSlots; ++slot) {
        const int key = waveKeyOf(k, slot);
        if (key == 0) return k.check(false, "a key of octave " + std::to_string(slot + 1) + " that plays a wave");
        const Processor moved = k.loaded(), still = k.loaded(), under = k.loaded(), plain = k.loaded();
        const XtSynth::Controls before = moved->currentControls();
        k.to(*moved, key);
        const int zone = zoneOf(k, slot, key);
        const auto& store = k.stores[(size_t)slot];
        const XtSynth::Controls now = moved->currentControls();
        XtSynth::Controls its = withWavesOf(xtPatchControls(store, zone, before), now);
        xtSharedOn(its, before);
        const std::string where = "the panel on octave " + std::to_string(slot + 1);
        k.check(now == its, where + ": its key's values on the parameters");
        k.check(moved->panelNumber() == slot * kXtZones + zone && moved->panelZone() == zone, where + ": its number");
        k.check(moved->patchZones() == xtPatchZones(store), where + ": its patch's zones counted");
        k.same(*moved, *still, { kFirstKey, kFirstKey + 1, key - 1, key, kLastKey }, where + ", as with no switch");
        k.to(*under, kFirstKey + 1);   // so the switch under the note is taken at its first try
        const auto between = [&](int block) {
            if (block == kHeldBlocks / 2) k.to(*under, key);
        };
        const std::vector<float> a = played(*under, { key, kFirstKey }, between);
        const std::vector<float> b = played(*plain, { key, kFirstKey });
        k.check(a == b, where + " under a held note: " + parting(a, b));
    }
}

// Edits of a key's zone, its patch's common and its wave: kept, and heard on that patch's keys alone
void editsKept(const Kit& k, int slot) {
    constexpr float kLevel = 31.0f, kCoarse = 5.0f;
    const int key = waveKeyOf(k, slot), zone = zoneOf(k, slot, key);
    const juce::String level = Params::kTvaLevel, coarse = Params::kPatchCoarse;
    // a V-Synth wave: a plain file's zone has no wave after a session, a limit from v683
    const juce::File wave = writeSoloWave(k.work, "key.wav", 22050);
    const auto edited = [&] {
        Processor p = k.loaded();
        k.to(*p, key);
        setParam(*p, level, kLevel);
        setParam(*p, coarse, kCoarse);
        p->loadFile(wave, 0);
        k.check(encodesDone(*p), "another wave on the key");
        return p;
    };
    const Processor stays = edited(), away = edited(), back = edited(), heard = edited(), still = k.loaded();
    k.to(*away, kFirstKey);
    k.check(paramValue(*away, coarse) == (float)xtPatchValue(k.stores[0], kCoarseId),
            "the first patch's own tune back on the parameters");
    const PluginKit kept = kitFromState(away->apvts.state);
    const auto& store = kept.stores[(size_t)slot - 1];
    const bool stored = !store.empty() && xtPatchValue(store, kLevelId, zone) == (int)kLevel
                        && xtPatchValue(store, kCoarseId) == (int)kCoarse;
    k.check(stored, "the edits in their patch's store");
    k.to(*back, kFirstKey);
    k.to(*back, key);
    k.check(paramValue(*back, level) == kLevel && paramValue(*back, coarse) == kCoarse,
            "the edits back on the parameters");
    juce::MemoryBlock on, off;
    back->getStateInformation(on);
    away->getStateInformation(off);
    const Processor again = restored(k.check, k.rom, on), apart = restored(k.check, k.rom, off);
    k.check(again->panelNumber() == back->panelNumber() && PluginKitKeys::current(*again) == key,
            "a session's panel on its key");
    const std::vector<int> its { key, key - 1, key };
    const std::vector<float> want = played(*heard, its);
    const auto sounds = [&](VSynthEmuProcessor& p, const std::string& what) {
        const std::vector<float> got = played(p, its);
        k.check(got == want, "the edited key " + what + ": " + parting(got, want));
    };
    k.check(!silent(want) && want != played(*k.loaded(), its), "the edits should be heard");
    sounds(*away, "with the panel gone back to the first patch");
    sounds(*back, "after a switch away and back");
    sounds(*again, "in a session with the panel on it");
    sounds(*apart, "in a session with the panel off it");
    k.same(*stays, *still, { kFirstKey, kFirstKey + 1 }, "another octave, as with no edit");
}

// The arpeggio, its tempo and the clock it goes by: the plugin's own names, one value of each apart from any kit's
void arpeggiate(VSynthEmuProcessor& p) {
    constexpr float kArpBpm = 233.0f;
    setParam(p, "clockSource", 0.0f);   // INT: the patch's tempo, whatever the host's
    setParam(p, Params::kPatchTempo, kArpBpm);
    setParam(p, "arpSwitch", 1.0f);
}

// The arpeggio set from a key of patch `slot` plays the kit's keys as set from the first patch's
void sharedHeard(const Kit& k, int slot) {
    const Processor there = k.loaded(), here = k.loaded(), still = k.loaded();
    k.to(*there, waveKeyOf(k, slot));
    arpeggiate(*there);
    arpeggiate(*here);
    const std::vector<int> keys { kFirstKey, kFirstKey + 1, kFirstKey, kFirstKey + 1 };
    k.same(*there, *here, keys, "the arpeggio set from another patch's key");
    k.check(played(*here, keys) != played(*still, keys), "the arpeggio should be heard");
}

// The tempo and the arpeggio from a key of patch `slot`: the kit's, kept as the panel moves, saved in the first patch
void sharedFrom(const Kit& k, int slot) {
    constexpr float kBpm = 91.0f;
    const Processor p = k.loaded();
    k.to(*p, waveKeyOf(k, slot));
    setParam(*p, Params::kPatchTempo, kBpm);
    setParam(*p, "arpSwitch", 1.0f);
    setParam(*p, "clockSource", 0.0f);   // the system's, off its default
    std::vector<uint8_t> bytes;
    std::string why;
    XtPatchFile saved;
    const bool written = patchFileOf(*p, p->getPatchName(), bytes, &why);
    const bool read = written && xtPatchRead(bytes.data(), bytes.size(), saved);
    k.check(read, "the kit's first patch should save: " + why);
    k.check(read && xtPatchValue(saved.store, kTempoId) == (int)(10 * kBpm), "with the kit's tempo");
    int moved = 0;
    for (int z = 0; read && z < kXtZones; ++z)
        moved += xtPatchValue(saved.store, kLevelId, z) != xtPatchValue(k.stores[0], kLevelId, z);
    k.check(moved == 0, "and its own zones, not the panel's patch's");
    k.check(read && currentZoneOf(saved.store) == currentZoneOf(k.stores[0]), "and its own Current Zone");
    k.to(*p, kFirstKey);
    k.check(paramValue(*p, Params::kPatchTempo) == kBpm && paramValue(*p, "arpSwitch") == 1.0f,
            "the kit's tempo and arpeggio stay as the panel moves");
    k.check(paramValue(*p, "clockSource") == 0.0f, "and the system's clock source");
    const PluginKit kept = kitFromState(p->apvts.state);
    const auto& store = kept.stores[(size_t)slot - 1];
    k.check(!store.empty() && xtPatchValue(store, kTempoId) == xtPatchValue(k.stores[(size_t)slot], kTempoId),
            "the other patch's own tempo stays its own");
}

} // namespace

int kitKeysTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "kitkeys" };
    const Processor romIn = newProcessor(rom);   // whose tables a patch's wave numbers are read by, below
    const ProjectPatches from = projectAt(writeKitProject(rom, work.getChildFile("KitKeys.prj")), "p00");
    Kit k { check, rom, work, from, {} };
    for (int slot = 0; slot < kXtKitSlots; ++slot) {
        XtPatchFile patch;
        const auto bytes = fileBytesOf(patchNumbered(from, kitPatchNumber(kKit, slot)));
        check(bytes && xtPatchRead(bytes->data(), bytes->size(), patch), "the kit's patch to compare with");
        k.stores[(size_t)slot] = patch.store;
    }
    keysOf(k);
    panelOnEach(k);
    constexpr int kEdited = 2, kFrom = 3;   // any slot past the first
    editsKept(k, kEdited);
    sharedFrom(k, kFrom);
    sharedHeard(k, kFrom);
    oneZoneTwoKeys(k, kFrom);
    kitProjectChecks(k, kEdited);
    return check.summary();
}
