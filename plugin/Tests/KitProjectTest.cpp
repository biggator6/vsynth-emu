// A project saved with the panel on another patch of a Rhythm Kit (v733; HARDWARE_FIRMWARE.md {#kit-panel}): the kit's
// first patch keeps its own waves, and a wave from outside given to one of its keys is the one written for it, not the one
// on the panel's zone of the same place in the other patch.  Run among VSynthEmuArpPluginTest's `kitkeys`.
#include "TestKitKeys.h"
#include "TestWave.h"
#include "../Source/PluginPatchFiles.h"
#include "../Source/PluginProjectSave.h"
#include <optional>
#include <utility>

namespace {

constexpr long kFirstFrames = 22050, kOtherFrames = 11025;   // told apart by their lengths

// A key of the first patch and one of patch `slot` on the same zone of each, both playing a wave
std::optional<std::pair<int, int>> sameZoneKeys(const Kit& k, int slot) {
    for (const int first : octaveOf(0))
        for (const int other : octaveOf(slot)) {
            const int zone = zoneOf(k, 0, first);
            if (zone == zoneOf(k, slot, other) && playsWave(k, 0, zone) && playsWave(k, slot, zone))
                return std::pair { first, other };
        }
    return std::nullopt;
}

void waveOn(const Kit& k, VSynthEmuProcessor& p, int key, const juce::String& name, long frames) {
    k.to(p, key);
    p.loadFile(writeSoloWave(k.work, name, frames), 0);
    k.check(encodesDone(p), "a wave from outside the project on key " + std::to_string(key));
}

// The first patch's store as a project saved in `dest` has it
std::vector<uint8_t> savedFirst(const Kit& k, VSynthEmuProcessor& p, const juce::File& dest) {
    ProjectSaved saved;
    std::string why;
    const juce::File first = patchNumbered(k.from, kitPatchNumber(kKit, 0));
    k.check(saveProject(p, first, dest, saved, &why) && encodesDone(p), "the kit's project should save: " + why);
    XtPatchFile read;
    const auto bytes = fileBytesOf(saved.patch);
    k.check(bytes && xtPatchRead(bytes->data(), bytes->size(), read), "and its first patch read");
    return read.store;
}

// How many of the first patch's Wave Numbers a save changed, zone `but`'s OSC 1 left out
int wavesMoved(const Kit& k, const std::vector<uint8_t>& store, int but) {
    int moved = 0;
    for (int at = 0; !store.empty() && at < kXtZones * 2; ++at)
        if (at != but * 2)
            moved += xtPatchWaveNumber(store, at / 2, at % 2) != xtPatchWaveNumber(k.stores[0], at / 2, at % 2);
    return moved;
}

// The length of the wave numbered `number` in a saved project; 0 for none
long savedWaveLength(const juce::File& project, int number) {
    for (const juce::File& f : project.getChildFile("Wave").findChildFiles(juce::File::findFiles, false)) {
        XtWaveFile wave;
        if (slotOfFile(f) == number && readVSynthWave(f, wave)) return static_cast<long>(wave.frames);
    }
    return 0;
}

} // namespace

void kitProjectChecks(const Kit& k, int slot) {
    constexpr int kNoZone = -1;
    const Processor p = k.loaded(), both = k.loaded();
    waveOn(k, *p, waveKeyOf(k, slot), "outside.wav", kFirstFrames);
    const int moved = wavesMoved(k, savedFirst(k, *p, k.work.getChildFile("Saved.prj")), kNoZone);
    k.check(moved == 0, "the first patch's zones on their own waves, not the panel's: " + std::to_string(moved)
            + " aren't");

    const auto keys = sameZoneKeys(k, slot);
    if (!keys) return k.check(false, "a zone of both patches with a wave");
    waveOn(k, *both, keys->first, "first.wav", kFirstFrames);
    waveOn(k, *both, keys->second, "other.wav", kOtherFrames);
    const juce::File dest = k.work.getChildFile("Both.prj");
    const std::vector<uint8_t> store = savedFirst(k, *both, dest);
    const int zone = zoneOf(k, 0, keys->first);
    k.check(wavesMoved(k, store, zone) == 0, "the first patch's other zones on their own waves");
    const long frames = store.empty() ? 0 : savedWaveLength(dest, xtPatchWaveNumber(store, zone, 0));
    k.check(frames == kFirstFrames, "the first patch's wave from outside, not the panel's: " + std::to_string(frames)
            + " frames");
}
