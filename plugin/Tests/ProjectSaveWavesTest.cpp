// A patch saved in its project with a wave changed (ProjectTest.h, v677; the user's report, 2026-12-07: a patch that
// starts with a wave, its wave changed, saved without the new one).  On a copy of the link test's project, so its own
// files stay as they are.
#include "ProjectTest.h"
#include "TestPatches.h"
#include "TestWave.h"
#include "../Source/PluginPatchFiles.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginProjectSave.h"
#include <string>

namespace {
constexpr int kOsc = 0;   // the OSC whose wave changes: the link test's patch plays its one wave on OSC 1
const char* const kOscFileKey = "loadedFilePath";   // where the session keeps that OSC's file

std::string numbers(int a, int b) { return std::to_string(a) + " against " + std::to_string(b); }
} // namespace

int fileCount(const juce::File& folder) {
    return folder.getNumberOfChildFiles(juce::File::findFiles | juce::File::ignoreHiddenFiles);
}

void projectSaveWavesChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& work,
                            TestChecks& check) {
    ProjectSaved r;
    std::string why;
    const juce::File project = work.getChildFile("Kept.prj"), waves = project.getChildFile("Wave");
    const bool copied = p.loadPatch(patch) && saveProject(p, patch, project, r, &why);
    check(copied, "the project's copy should be made: " + why);
    if (!copied) return;
    const juce::File own = r.patch;
    const int was = savedWave(own, kOsc), held = fileCount(waves);
    check(p.loadPatch(own) && p.hasFileLoaded(kOsc) && was > 0, "the copy's patch should load with its wave");
    const juce::String name = p.getPatchName();

    check(work.getChildFile("Outside").createDirectory(), "the outside wave's folder should be made");
    const juce::File plain = writeTestWave(work.getChildFile("Outside"), 1);
    p.loadFile(plain, kOsc);
    check(encodesDone(p) && savePatchInProject(p, name, own, &why) && encodesDone(p),
          "a patch with its wave changed should save: " + why);
    const juce::File in = waves.getChildFile(juce::String(was + 1).paddedLeft('0', 3) + " " + patchNameOfFile(plain)
                                             + ".wav");
    XtWaveFile written;   // v703 (d-30): the plain WAV as the XT's file of the type the plugin plays it as
    check(readVSynthWave(in, written) && written.encodeType != 0 && fileCount(waves) == held + 1,
          "a changed wave should go into the project's Wave folder at the next slot, the XT's file of it: files "
              + numbers(fileCount(waves), held + 1));
    check(savedWave(own, kOsc) == was + 1,
          "the saved patch should play the changed wave's slot: " + numbers(savedWave(own, kOsc), was + 1));

    check(savePatchInProject(p, name, own, &why) && fileCount(waves) == held + 1 && savedWave(own, kOsc) == was + 1,
          "saved again, the wave should stay at its slot with no second copy: files "
              + numbers(fileCount(waves), held + 1));
    check(p.loadPatch(own) && p.apvts.state[kOscFileKey].toString() == in.getFullPathName(),
          "loaded again, the patch should play the wave it was saved with: "
              + p.apvts.state[kOscFileKey].toString().toStdString());

    const juce::File other = nextSlotFile(own.getParentDirectory(), "Other", "p00");
    check(savePatchInProject(p, "Other", other, &why) && savedWave(other, kOsc) == was + 1
              && fileCount(waves) == held + 1,
          "saved as another patch, a wave of the project should keep its own slot: "
              + numbers(savedWave(other, kOsc), was + 1));

    p.loadFile(findWave(waves, was), kOsc);   // the project's first wave back on the OSC
    const juce::File loose = work.getChildFile("Loose").getChildFile("Loose.p00");
    check(loose.getParentDirectory().createDirectory() && savePatchInProject(p, name, loose, &why)
              && savedWave(loose, kOsc) == was + 1 && !work.getChildFile("Wave").exists(),
          "in a folder that is no project's, a save should keep the loaded patch's Wave Number and copy nothing: "
              + numbers(savedWave(loose, kOsc), was + 1));
    check(savePatchInProject(p, name, own, &why) && savedWave(own, kOsc) == was && fileCount(waves) == held + 1,
          "the project's first wave put back should save its own slot: " + numbers(savedWave(own, kOsc), was));

    // v703: a plain file in the project's own Wave folder (as Import Wave puts one, v610) keeps its slot, and the patch
    // loaded again plays it as a plain file (v677's plain load: the saves above now give the XT's own file)
    const juce::File plainIn = nextSlotFile(waves, patchNameOfFile(plain), "wav");
    check(!plainIn.existsAsFile() && plain.copyFileTo(plainIn),
          "a plain file should go into the project's own Wave folder");
    p.loadFile(plainIn, kOsc);
    const int plainSlot = slotOfFile(plainIn).value_or(-1);
    check(encodesDone(p) && savePatchInProject(p, name, own, &why) && savedWave(own, kOsc) == plainSlot,
          "a plain file of the project's own should keep its slot: " + numbers(savedWave(own, kOsc), plainSlot));
    check(p.loadPatch(own) && p.apvts.state[kOscFileKey].toString() == plainIn.getFullPathName(),
          "loaded again, the patch should play the project's plain file: "
              + p.apvts.state[kOscFileKey].toString().toStdString());
}
