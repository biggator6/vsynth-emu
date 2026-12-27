// A zone's own wave in a project's save (v685).  On the image's first kit that opens off zone 1 (TestPatches.h's
// kitOffZone1), as a project in this run's folder: zone 1 given a wave from outside the project while it is the panel,
// OSC 1 on PCM; the panel moved back to the kit's own zone; the project saved as a new one.  The wave is written into
// the new project's Wave folder at a slot, the saved patch's zone 1 OSC 1 names that slot, and the saved patch, loaded and
// switched to zone 1, plays it.
#include "ZoneProjectTest.h"
#include "TestChecks.h"
#include "TestControls.h"
#include "TestPatches.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginPatchFiles.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginProjectSave.h"
#include "../Source/PluginZonePanel.h"
#include "../Source/XtPatch.h"

namespace {
constexpr long kFrames = 22050;   // half a second at 44.1 kHz
constexpr float kPcm = 1.0f;      // OSC Type's choice PCM (ANALOG, PCM, EXT IN)
constexpr int kZone = 0;          // the zone given its own wave: zone 1, the kit's own being another
constexpr int kOsc = 0;           // OSC 1
}

int zoneProjectTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "zone project" };
    VSynthEmuProcessor p;
    check(p.setRomFile(rom), "the image should load");
    const std::vector<ImagePatch> patches = imagePatches(rom);
    const ImagePatch* kit = kitOffZone1(patches);
    if (kit == nullptr) {
        check(false, "a kit of the image's that opens off zone 1");
        return check.summary();
    }
    const juce::File patch = patchOnDisk(rom, *kit, work.getChildFile("ZoneProject/Kit"));
    const int own = currentZoneOf(kit->store);
    check(p.loadPatch(patch) && encodesDone(p) && PluginZonePanel::select(p, kZone), "the kit on zone 1");
    const juce::File folder = work.getChildFile("Outside");
    check(folder.createDirectory(), "the outside wave's folder");   // writeSoloWave writes into a folder that is there
    const juce::File outside = writeSoloWave(folder, "outside.wav", kFrames);
    setParam(p, Params::oscId(kOsc, Params::kOscType), kPcm);
    p.loadFile(outside, kOsc);
    check(p.getLoadedFileName(kOsc) == outside.getFileName(), "the outside wave on zone 1's OSC 1");
    // v730: the zone's OSC's Information, which the save should write into its wave though another zone is on the panel
    const XtWaveInfo info { 71, 0, 987654, 2, 1 };
    setParam(p, Params::oscId(kOsc, Params::kRootKey), static_cast<float>(info.originalKey));
    setParam(p, Params::oscId(kOsc, Params::kOrigTempo), 98.7654f);
    setParam(p, Params::oscId(kOsc, Params::kLoopMode), static_cast<float>(info.fwdMode));
    check(encodesDone(p) && PluginZonePanel::select(p, own), "the outside wave encoded, the kit's own zone again");
    ProjectSaved saved;
    std::string why;
    const juce::File dest = work.getChildFile("ZoneProject/Saved");
    check(saveProject(p, patch, dest, saved, &why) && encodesDone(p), "the project should save: " + why);
    const juce::Array<juce::File> copies =
        dest.getChildFile("Wave").findChildFiles(juce::File::findFiles, false, "* outside.wav");
    check(copies.size() == 1, "zone 1's wave written into the project");
    if (copies.size() != 1) return check.summary();
    XtWaveFile wave;
    const bool waveRead = readVSynthWave(copies[0], wave);
    check(waveRead && XtWaveInfo { wave.originalKey, wave.headerCents, wave.tempo, wave.fwdMode, wave.bwdMode } == info,
          "zone 1's wave written with its OSC's Original Key, Original Tempo and Loop Mode: "
              + std::to_string(waveRead) + ", " + std::to_string(wave.originalKey) + " "
              + std::to_string(wave.headerCents) + " " + std::to_string(wave.tempo) + " " + std::to_string(wave.fwdMode)
              + " " + std::to_string(wave.bwdMode) + ", " + copies[0].getFileName().toStdString());
    const std::optional<int> slot = slotOfFile(copies[0]);
    juce::MemoryBlock bytes;
    XtPatchFile read;
    const bool readable = saved.patch.loadFileAsData(bytes)
                          && xtPatchRead(static_cast<const uint8_t*>(bytes.getData()), bytes.getSize(), read);
    check(readable && slot && xtPatchWaveNumber(read.store, kZone, kOsc) == *slot,
          "the saved patch's zone 1 names the wave's slot");
    VSynthEmuProcessor q;
    q.setRomFile(rom);
    check(q.loadPatch(saved.patch) && encodesDone(q) && PluginZonePanel::select(q, kZone)
              && q.getLoadedFileName(kOsc) == copies[0].getFileName(),
          "the saved patch plays it on zone 1");
    return check.summary();
}
