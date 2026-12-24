// A VC-2 project saved (v803; PluginVc2Project.cpp), VSynthEmuArpPluginTest's part for it, on the disk image's Internal.vc2
// in the test's own app folder: 128 patches, 58 wave links, three .s00 files.  Saved unchanged, the new project holds
// the same files byte for byte; an edit is in the browsed patch's slot and in no other file; a folder there already is
// refused.  A patch from no project goes with the patches beside it and one with no file at slot 001, each with the
// factory's links and system files.
#include "TestControls.h"
#include "TestPatches.h"
#include "Vc2PatchPluginTest.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/PluginVc2Project.h"

namespace {
constexpr int kBankPatches = 128, kLinks = 58, kSystemFiles = 3;   // [FW] the image's Internal.vc2
constexpr int kTvaLevel = 0x2da;                                   // [FW] TVA Level
constexpr int kBrowsed = 6;                                        // the bank's 007
constexpr int kFiles = juce::File::findFiles;

// What every project must have for the XT, whatever its patches: the bank's links and system files
void linksAndSystem(TestChecks& check, const juce::File& bank, const juce::File& project, const std::string& what) {
    int system = 0;
    for (const juce::File& f : bank.findChildFiles(kFiles, false, "*.s00"))
        system += f.hasIdenticalContentTo(project.getChildFile(f.getFileName())) ? 1 : 0;
    const juce::File links = project.getChildFile("Wave");
    check(links.getNumberOfChildFiles(kFiles) == kLinks && filesApart(bank.getChildFile("Wave"), links).isEmpty(),
          what + " should have the 58 wave links");
    check(system == kSystemFiles, what + " should have the three system files");
}

void fromTheBank(TestChecks& check, VSynthEmuProcessor& p, const juce::File& bank, const juce::File& work) {
    const juce::File patch = projectAt(bank, "p02").patches[kBrowsed];
    const juce::File same = work.getChildFile("Same.vc2"), edited = work.getChildFile("Edited.vc2");
    ProjectSaved r;
    std::string why;
    check(p.loadVc2Patch(patch) && saveVc2Project(p, patch, same, r, &why), "the bank should save: " + why);
    check(filesApart(bank, same).isEmpty(),
          "a project saved unchanged should hold its files byte for byte: " + filesApart(bank, same).toStdString());
    check(r.patches == kBankPatches && r.waves == kLinks && r.patch.getFileName() == patch.getFileName(),
          "the save should say 128 patches and 58 waves, its patch in its slot");
    check(!saveVc2Project(p, patch, same, r, &why) && filesApart(bank, same).isEmpty(),
          "a project's folder that's there already should be refused, and left as it was");

    const juce::String level = vc2HostParamId(kTvaLevel, 0, 0);
    const float moved = paramValue(p, level) == 1.0f ? 2.0f : 1.0f;
    setParam(p, level, moved);
    check(saveVc2Project(p, patch, edited, r, &why), "an edited patch's project should save: " + why);
    VSynthEmuProcessor back(PluginMode::vc2);
    check(back.loadVc2Patch(r.patch) && paramValue(back, level) == moved,
          "the patch loaded from the new project should have the edit");
    check(patch.copyFileTo(r.patch) && filesApart(bank, edited).isEmpty(), "and no other file of it should");
}

void fromNoProject(TestChecks& check, VSynthEmuProcessor& p, const juce::File& bank, const juce::File& work) {
    const juce::Array<juce::File> patches = projectAt(bank, "p02").patches;
    const juce::File folder = work.getChildFile("loose");
    check(folder.createDirectory().wasOk(), "the loose patches' folder should be made");
    for (const int k : { 0, 1 })
        check(patches[k].copyFileTo(folder.getChildFile(patches[k].getFileName())), "a loose patch should be put");
    const juce::File loose = folder.getChildFile(patches[1].getFileName());
    ProjectSaved r;
    std::string why;
    const juce::File beside = work.getChildFile("Beside.vc2"), alone = work.getChildFile("Alone.vc2");
    check(p.loadVc2Patch(loose) && saveVc2Project(p, loose, beside, r, &why), "a loose patch should save: " + why);
    check(filesApart(folder, beside.getChildFile("Patch")).isEmpty() && r.patches == 2,
          "a loose patch's project should have the two patches of its folder");
    linksAndSystem(check, bank, beside, "a loose patch's project");

    VSynthEmuProcessor fresh(PluginMode::vc2);
    check(saveVc2Project(fresh, juce::File(), alone, r, &why), "no patch should save: " + why);
    const juce::File only = alone.getChildFile("Patch");
    check(r.patches == 1 && r.waves == kLinks && only.getNumberOfChildFiles(kFiles) == 1
              && r.patch == only.getChildFile("001 INIT PATCH.p02"),
          "with no patch the project should be 001 INIT PATCH alone, not " + r.patch.getFileName().toStdString());
    check(fresh.vc2PatchName() == "INIT PATCH" && fresh.loadVc2Patch(r.patch), "and it should be the patch playing");
    linksAndSystem(check, bank, alone, "a project of one patch");
}
} // namespace

void vc2ProjectSaveChecks(TestChecks& check, const juce::File& rom, const juce::File& work) {
    VSynthEmuProcessor p(PluginMode::vc2);
    p.setRomFile(rom);
    std::string why;
    const juce::File bank = factoryProject(PluginMode::vc2), to = work.getChildFile("vc2projects");
    check(writeFactoryBank(PluginMode::vc2, &why) && to.createDirectory().wasOk(), "the bank should be there: " + why);
    if (projectAt(bank, "p02").patches.size() != kBankPatches) return check(false, "the bank should be 128 patches");
    fromTheBank(check, p, bank, to);
    fromNoProject(check, p, bank, to);
}
