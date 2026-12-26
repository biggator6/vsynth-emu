// PATCH Copy and RHYTHM Copy on what plays: see PluginPatchCopy.h (v736).
#include "PluginPatchCopy.h"
#include "PluginKitKeys.h"
#include "PluginPatchParts.h"
#include "PluginPatchSave.h"
#include "PluginProcessor.h"
#include "XtPatch.h"
#include "XtSynthZones.h"
#include <utility>

using xtfile::fail;

namespace {

// Where a copy comes from: the store, its zone, and the patch's file or, of what plays, the zone's number in the synth
struct Source {
    std::vector<uint8_t> store;
    int zone = 0;
    std::optional<int> playing;
    juce::File file;
};

// What plays in slot `slot` as a save would write it now
bool storeNow(const VSynthEmuProcessor& p, int slot, std::vector<uint8_t>& store, std::string* why) {
    std::vector<uint8_t> bytes;
    XtPatchFile read;
    if (!patchFileOf(p, PatchToSave { slot, p.getPatchName() }, bytes, why)) return false;
    if (!xtPatchRead(bytes.data(), bytes.size(), read, why)) return false;
    store = std::move(read.store);
    return true;
}

bool sourceNow(VSynthEmuProcessor& p, int at, Source& from, std::string* why) {
    int number = at;
    if (PluginKits::playing(p) != 0) {
        const std::vector<KitKey> keys = PluginKitKeys::all(p);
        const int key = at - kKitFirstKey;
        if (key < 0 || key >= (int)keys.size()) return fail(why, "no such key of the kit");
        number = keys[(size_t)key].number;
    }
    from.zone = number % kXtZones;
    from.playing = number;
    return storeNow(p, number / kXtZones, from.store, why);
}

bool sourceStored(const VSynthEmuProcessor& p, const ProjectPatches& project, const PluginCopyAsk& ask, Source& from,
                  std::string* why) {
    const bool kit = PluginKits::playing(p) != 0;
    const int slot = kit && xtCopyOfZone(ask.part) ? xtKitSlot(ask.fromAt).value_or(0) : 0;
    const int number = kit ? kitPatchNumber(*ask.stored, slot) : 0;
    from.file = kit ? patchNumbered(project, number) : project.patches[*ask.stored];
    if (from.file == juce::File())
        return fail(why, (projectName(project) + " holds no patch " + juce::String(number)).toRawUTF8());
    XtPatchFile read;
    const auto bytes = fileBytesOf(from.file);
    if (!bytes) return fail(why, (from.file.getFileName() + " can't be read").toRawUTF8());
    if (!xtPatchRead(bytes->data(), bytes->size(), read, why)) return false;
    from.store = std::move(read.store);
    from.zone = kit ? xtStoreZoneOf(from.store, ask.fromAt) : ask.fromAt;
    return true;
}

bool panelTo(VSynthEmuProcessor& p, int at, std::string* why) {
    juce::String said;
    const bool there = PluginKits::playing(p) != 0 ? PluginKitKeys::select(p, at, &said)
                                                   : PluginZonePanel::select(p, at, &said);
    return there || fail(why, said.toRawUTF8());
}

// The panel's zone of `store` onto it, what the kit's patches share and the system's staying; and the wave of each OSC
// the copy brought: one playing with its own settings as they are now (its key, tempo and loop, which no patch holds)
void zoneOnto(VSynthEmuProcessor& p, const std::vector<uint8_t>& store, const Source& from, const XtPatchCopy& what) {
    const XtSynth::Controls now = p.currentControls();
    const bool all = what.part == XtCopyPart::zone;
    const auto brought = [&](int osc) { return all || (what.part == XtCopyPart::osc && what.toUnit == osc); };
    XtSynth::Controls base = now;
    std::array<std::optional<PluginWaveTaken>, 2> taken;
    for (int k = 0; k < 2; ++k) {
        if (!from.playing || !brought(k)) continue;
        taken[(size_t)k] = PluginZonePanel::taken(p, *from.playing, all ? k : what.fromUnit);
        oscSettings(base, k) = taken[(size_t)k]->osc;
    }
    XtSynth::Controls c = xtPatchControls(store, what.toZone, base);
    xtSystemOn(c, now);
    xtSharedOn(c, now);
    std::array<std::optional<PatchOscWave>, 2> stored;
    juce::StringArray notes;
    const juce::File folder = from.file.getParentDirectory().getSiblingFile("Wave");
    for (int k = 0; k < 2; ++k) {
        if (taken[(size_t)k]) oscSettings(c, k).loop = taken[(size_t)k]->osc.loop;
        else if (brought(k))
            stored[(size_t)k].emplace().find(folder, xtPatchWaveNumber(store, what.toZone, k), c, k, notes);
        else oscSettings(c, k) = oscSettings(base, k);   // a wave that loops whatever its switch says goes on so
    }
    PluginZonePanel::put(p, c, std::move(taken));
    for (int k = 0; k < 2; ++k)
        if (stored[(size_t)k]) PluginPatchParts::wave(p, *stored[(size_t)k], k);
    PluginPatchParts::missing(p, notes);
}

} // namespace

juce::String PluginPatchCopy::whyNot(const PluginCopyAsk& ask) {
    return ask.stored || xtCopyOfZone(ask.part) ? juce::String()
                                                : "The whole patch has one of it: choose another patch to copy it from";
}

bool PluginPatchCopy::run(VSynthEmuProcessor& p, const ProjectPatches& project, const PluginCopyAsk& ask,
                          std::string* why) {
    if (!p.hasRom()) return fail(why, "a copy needs the firmware image");
    if (const juce::String none = whyNot(ask); none.isNotEmpty()) return fail(why, none.toRawUTF8());
    p.compare().stop();
    const bool ofZone = xtCopyOfZone(ask.part);
    if (ofZone && !PluginZonePanel::settled(p)) return fail(why, kZoneSwitchBusy);
    Source from;
    if (!(ask.stored ? sourceStored(p, project, ask, from, why) : sourceNow(p, ask.fromAt, from, why))) return false;
    if (ofZone && !panelTo(p, ask.toAt, why)) return false;
    const int slot = ofZone ? p.panelNumber() / kXtZones : 0;
    const XtPatchCopy what { ask.part, from.zone, ofZone ? p.panelZone() : 0, ask.fromUnit, ask.toUnit };
    std::vector<uint8_t> store;
    if (!storeNow(p, slot, store, why) || !xtFwPatchCopy(store, from.store, what, why)) return false;
    if (ofZone) zoneOnto(p, store, from, what);
    else if (ask.part >= XtCopyPart::arpeggio) PluginPatchParts::steps(p, store);
    else PluginPatchParts::effects(p, store);
    PluginPatchParts::keep(p, store, slot);
    return true;
}
