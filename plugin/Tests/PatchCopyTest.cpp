// PATCH Copy and RHYTHM Copy through the processor (v736; HARDWARE_FIRMWARE.md {#patch-copy}), on TestKits.h's project.
// A patch, its nine parts one after the other, from what plays and from another patch: after each the patch as a save
// writes it is the one before with rom.2's own copy made on it (xt_files checks that copy against the XT's windows), the
// panel is on the zone copied to, and its values and waves are those of that patch loaded; at the end the processor
// and that patch loaded sound the same, and its session does on the panel's zone.
// An OSC with a wave from outside, its edits and its settings not saved yet: all of it on the OSC it is copied to.
// A Rhythm Kit: a key onto a key of another octave, from the kit playing and from another; the whole patch's parts onto
// its first patch, the panel staying; saved and loaded again it sounds the same.
// What there is no copy of refused, nothing changed.
// Run by VSynthEmuArpPluginTest after the kit's tools, or alone (`VSynthEmuArpPluginTest rom patchcopy`).
#include "KitPluginTest.h"
#include "TestKitKeys.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginPatchCopy.h"
#include "../Source/PluginPatchSave.h"
#include "../Source/PluginProjectSave.h"
#include "../Source/XtFwPatchFile.h"

namespace {

using Store = std::vector<uint8_t>;

constexpr int kPlays = 494, kOther = 496;   // two of the project's patches of many zones, as patches alone
constexpr std::array<const char*, kXtCopyParts> kPartWords { "zone", "osc", "cosm", "tva", "mfx",
                                                             "chorus", "reverb", "arpeggio", "steps" };

// What plays in slot `slot` as a save would write it
Store savedStore(const VSynthEmuProcessor& p, int slot = 0) {
    Store file;
    patchFileOf(p, PatchToSave { slot, p.getPatchName() }, file);
    return xtPatchStoreOf(file);
}

struct Copies {
    TestChecks& check;
    juce::File rom, work;
    ProjectPatches from;

    // A copy made; one refused as the load's own Encode Type change encodes is asked again once it has
    void make(VSynthEmuProcessor& p, const PluginCopyAsk& ask, const std::string& what) const {
        std::string why;
        const auto run = [&] { return PluginPatchCopy::run(p, from, ask, &why); };
        check(run() || (encodesDone(p) && run()), what + " should copy: " + why);
        check(encodesDone(p), what + ": its waves");
    }
    int placeOf(int number) const { return from.patches.indexOf(patchNumbered(from, number)); }
    Store storeOfFile(int number) const { return xtPatchStoreOf(*fileBytesOf(patchNumbered(from, number))); }
    // `store` as a patch of the project's, loaded
    Processor loaded(const Store& store) const {
        Store bytes;
        check(xtFwPatchFile(store, bytes), "a patch's file");
        const juce::File file = from.project.getChildFile("Patch/001 Copied.p00");
        writeTestFile(file, bytes);
        Processor p = newProcessor(rom);
        check(p->loadPatch(file) && encodesDone(*p), "the copied patch should load");
        return p;
    }
};

// rom.2's copy on `store`, which then opens on the zone copied to, where the copy is a zone's
Store copied(Store store, const Store& from, const XtPatchCopy& what) {
    xtFwPatchCopy(store, from, what);
    if (xtCopyOfZone(what.part)) xtFwPatchSet(store, { { kCurrentZoneId, what.toZone } });
    return store;
}

// A zone of the store, past `after`, whose OSC `osc` plays a wave; the store's last for none
int waveZone(const Store& store, int osc, int after) {
    for (int z = after + 1; z < xtPatchZones(store); ++z) {
        const XtSynth::Controls c = xtPatchControls(store, z, XtSynth::Controls {});
        const XtSynth::OscControls& o = osc != 0 ? c.osc2 : static_cast<const XtSynth::OscControls&>(c);
        if (o.on && o.oscType == 1 && xtPatchWaveNumber(store, z, osc) > 0) return z;
    }
    return xtPatchZones(store) - 1;
}

// The values shown, an OSC that plays no wave without the loop mode its last wave left there
XtSynth::Controls shownBy(const VSynthEmuProcessor& p) {
    XtSynth::Controls c = p.currentControls();
    for (XtSynth::OscControls* o : { static_cast<XtSynth::OscControls*>(&c), &c.osc2 })
        if (o->oscType != 1) o->loopMode = 0;
    return c;
}

// `p` after a copy against `expected`, and against it loaded
void sameAsLoaded(const Copies& t, VSynthEmuProcessor& p, const Store& expected, const std::string& name) {
    const Store store = savedStore(p);
    t.check(store == expected, name + ": as rom.2's copy; " + idsMoved(expected, store));
    const Processor fresh = t.loaded(expected);
    PluginZonePanel::select(*fresh, p.panelZone());
    t.check(shownBy(p) == shownBy(*fresh), name + ": the parameters");
    for (int k = 0; k < 2; ++k) {
        const std::string plays = p.getLoadedFileName(k).toStdString(), its = fresh->getLoadedFileName(k).toStdString();
        t.check(plays == its, name + ": OSC " + std::to_string(k + 1) + " plays " + plays + ", not " + its);
    }
}

// Each part of patches in turn, and what plays after all of them
void ofPatch(const Copies& t) {
    const Store other = t.storeOfFile(kOther);
    const Processor p = t.loaded(t.storeOfFile(kPlays));
    Store store = savedStore(*p);
    int changed = 0, zone = 0;
    for (int i = 0; i < 2 * static_cast<int>(kXtCopyParts); ++i) {
        const auto part = static_cast<XtCopyPart>(i / 2);
        const bool stored = i % 2 != 0;
        if (!stored && !xtCopyOfZone(part)) continue;
        const Store& source = stored ? other : store;
        const int unit = stored ? 1 : 0, fromZone = waveZone(source, unit, zone % 3);
        zone = (zone + 2) % xtPatchZones(store);
        PluginCopyAsk ask { part, std::nullopt, fromZone, zone, unit, 1 - unit };
        if (stored) ask.stored = t.placeOf(kOther);
        const std::string name = std::string(kPartWords[(size_t)i / 2])
                                 + (stored ? " from another patch" : " from the patch");
        const int panel = p->panelZone();
        const Store expected = copied(store, source, { part, fromZone, zone, unit, 1 - unit });
        changed += expected != store;
        t.make(*p, ask, name);
        t.check(p->panelZone() == (xtCopyOfZone(part) ? zone : panel), name + ": the panel's zone");
        sameAsLoaded(t, *p, expected, name);
        store = expected;
    }
    constexpr int kMostChange = 10;
    t.check(changed >= kMostChange, "the copies should change the patch: " + std::to_string(changed));
    std::vector<int> keys;
    const XtSynth::Controls common = xtPatchControls(store, 0, XtSynth::Controls {});
    for (int z = 0; z < xtPatchZones(store); ++z) keys.push_back(xtZoneKeys(common.zoneUpper, z).lo);
    juce::MemoryBlock session;
    p->getStateInformation(session);
    const std::vector<float> fresh = played(*t.loaded(store), keys);
    const std::vector<float> now = played(*p, keys);
    t.check(!silent(fresh), "the copied patch should sound");
    t.check(now == fresh, "the patch copied into, as loaded: " + parting(now, fresh));
    // Its session on the panel's zone: a zone the panel left loses there, copy or no copy (from v683), the loop of a
    // wave that loops whatever its switch says (research/VSYNTH_FEATURES_PLAN.md {#feat-patch})
    const std::vector<int> shown { keys[(size_t)p->panelZone()] };
    const Processor again = restored(t.check, t.rom, session), whole = t.loaded(store);
    const std::vector<float> a = played(*again, shown), b = played(*whole, shown);
    t.check(!silent(a) && a == b, "its session, as loaded: " + parting(a, b));
}

// A wave from outside with a loop and a fine tune of its own on OSC 1, copied to OSC 2 of another zone or its own
void unsavedWave(const Copies& t, bool ownZone) {
    constexpr int kFine = 25, kTo = 1;
    constexpr float kLoopStart = 0.25f, kKey = 65.0f;
    const Processor p = t.loaded(t.storeOfFile(kPlays));
    PluginZonePanel::settled(*p);   // the load's own Encode Type change acted on, as a host's message loop would
    p->loadFile(writeSoloWave(t.work, "copied.wav", 22050), 0);
    setParam(*p, Params::oscId(0, Params::kRootKey), kKey);
    setParam(*p, Params::oscId(0, Params::kLoopStart), kLoopStart);
    PluginWaveEdits::setFine(*p, 0, kFine);
    t.check(encodesDone(*p), "the wave from outside");
    const int from = p->panelZone(), other = from == kTo ? kTo + 1 : kTo, to = ownZone ? from : other;
    const auto encoded = PluginWaveEdits::encoded(*p, 0);
    const XtSynth::Controls was = p->currentControls();
    t.make(*p, { XtCopyPart::osc, std::nullopt, from, to, 0, 1 }, "an OSC with a wave from outside");
    t.check(p->getLoadedFileName(1) == "copied.wav", "its wave on OSC 2");
    t.check(PluginWaveEdits::encoded(*p, 1) == encoded && encoded != nullptr, "as it was encoded, not again");
    t.check(PluginWaveEdits::fine(*p, 1) == kFine, "with its edits");
    const XtSynth::Controls now = p->currentControls();
    t.check(now.osc2 == static_cast<const XtSynth::OscControls&>(was), "and every setting of it");
    PluginZonePanel::select(*p, from);
    const XtSynth::Controls there = p->currentControls();
    const bool stays = static_cast<const XtSynth::OscControls&>(there)
                       == static_cast<const XtSynth::OscControls&>(was);
    t.check(stays && p->getLoadedFileName(0) == "copied.wav", "the OSC copied from stays");
    t.check(ownZone || there == was, "and its zone");
}

void ofKit(const Copies& t) {
    constexpr int kOtherKit = 2, kFromSlot = 2, kToSlot = 4, kStoredSlot = 3;
    const juce::File project = t.work.getChildFile("KitCopies.prj");
    t.check(t.from.project.copyDirectoryTo(project), "a copy of the project");
    const Copies own { t.check, t.rom, t.work, projectAt(project, "p00") };
    Kit k { t.check, t.rom, t.work, own.from, {} };
    for (size_t s = 0; s < k.stores.size(); ++s) k.stores[s] = own.storeOfFile(kitPatchNumber(kKit, (int)s));
    const int fromKey = waveKeyOf(k, kFromSlot), toKey = waveKeyOf(k, kToSlot);
    const Processor p = k.loaded();
    k.to(*p, fromKey);
    setParam(*p, Params::kTvaLevel, 31.0f);
    p->loadFile(writeSoloWave(t.work, "kitcopied.wav", 22050), 0);
    t.check(encodesDone(*p), "a wave from outside");
    const int zone = zoneOf(k, kToSlot, toKey);
    const Store before = savedStore(*p, kToSlot), source = savedStore(*p, kFromSlot);
    own.make(*p, { XtCopyPart::zone, std::nullopt, fromKey, toKey }, "a key onto a key");
    t.check(PluginKitKeys::current(*p) == toKey, "the panel on the key copied to");
    t.check(p->getLoadedFileName(0) == "kitcopied.wav", "with its wave");
    const XtPatchCopy whole { XtCopyPart::zone, zoneOf(k, kFromSlot, fromKey), zone };
    t.check(savedStore(*p, kToSlot) == copied(before, source, whole), "the key's zone, in its patch");
    t.check(savedStore(*p, kFromSlot) == source, "the patch copied from as it was");

    const int storedKey = octaveOf(kStoredSlot).front() + 3, next = octaveOf(kStoredSlot).back();
    const Store there = own.storeOfFile(kitPatchNumber(kOtherKit, kStoredSlot)), was = savedStore(*p, kStoredSlot);
    own.make(*p, { XtCopyPart::tva, kOtherKit, storedKey, next }, "a key of another kit");
    const XtPatchCopy tva { XtCopyPart::tva, xtStoreZoneOf(there, storedKey), zoneOf(k, kStoredSlot, next) };
    t.check(savedStore(*p, kStoredSlot) == copied(was, there, tva), "another kit's key, by its own patch there");

    const Store kitsFirst = savedStore(*p), others = own.storeOfFile(kitPatchNumber(kOtherKit, 0));
    const int panel = p->panelNumber();
    for (const XtCopyPart part : { XtCopyPart::reverb, XtCopyPart::steps }) {
        const std::string name = std::string("the kit's ") + kPartWords[(size_t)part];
        const Store first = savedStore(*p);
        own.make(*p, { part, kOtherKit }, name);
        t.check(savedStore(*p) == copied(first, others, { part }), name + " onto its first patch");
    }
    t.check(savedStore(*p) != kitsFirst && p->panelNumber() == panel, "changed, the panel where it was");

    std::string why;
    t.check(saveKit(*p, project.getChildFile("Patch"), kKit, &why) && encodesDone(*p), "the kit saved: " + why);
    const Processor again = withKit(t.check, t.rom, projectAt(project, "p00"), kKit);
    k.same(*p, *again, { kFirstKey, fromKey, toKey, storedKey, next }, "the kit copied in, saved and loaded");

    const PluginCopyAsk gone { XtCopyPart::osc, kOtherKit, octaveOf(kFromSlot).front(), toKey };
    t.check(!PluginPatchCopy::run(*p, own.from, gone, &why) && why.find("500") != std::string::npos,
            "a number with no patch refused, and named: " + why);
}

void refused(const Copies& t) {
    const Processor p = t.loaded(t.storeOfFile(kPlays));
    const Store was = savedStore(*p);
    std::string why;
    for (int i = static_cast<int>(XtCopyPart::mfx); i < static_cast<int>(kXtCopyParts); ++i) {
        why.clear();
        t.check(!PluginPatchCopy::run(*p, t.from, { static_cast<XtCopyPart>(i) }, &why) && !why.empty(),
                "a part there is one of, from the patch itself");
    }
    t.check(!PluginPatchCopy::run(*p, t.from, { XtCopyPart::zone, std::nullopt, 0, kXtZones }, &why), "no zone 17");
    t.check(savedStore(*p) == was, "and nothing changed");
}

} // namespace

int patchCopyTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "patchcopy" };
    const Processor romIn = newProcessor(rom);   // whose tables a patch's wave numbers are read by
    const juce::File project = writeKitProject(rom, work.getChildFile("Copies.prj"));
    const Copies t { check, rom, work, projectAt(project, "p00") };
    ofPatch(t);
    unsavedWave(t, false);
    unsavedWave(t, true);
    refused(t);
    ofKit(t);
    return check.summary();
}
