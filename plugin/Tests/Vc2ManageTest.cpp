// The VC-2's patches managed (v804; PluginVc2Manage.cpp, UiVc2Manage.cpp), VSynthEmuArpPluginTest's part for it, on a
// project saved from the factory bank in the test's own folder.  Compare: other patches play as their files have them,
// and the edit comes back whole.  The Patch Controller Copy: the range's patches take the edited patch's sources and
// sensitivities and keep their destinations and their names, and no other file moves.  Delete: refused for the factory
// project (as the copy is).  The menu's rows say what can be done.  Not run: a file really going to the user's Trash.
#include "TestControls.h"
#include "TestPatches.h"
#include "Vc2PatchPluginTest.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/PluginVc2Project.h"
#include "../Source/UiVc2Manage.h"
#include "../Source/Vc2PatchFile.h"
#include "../Source/Vc2PatchStore.h"

namespace {
constexpr int kTvaLevel = 0x2da, kSource = 0x16a, kDest = 0x16b, kSens = 0x16c, kSens2 = 0x16e;   // [FW] control 1's
constexpr int kFrom = 9, kTo = 12, kBrowsed = 6;   // 010 to 013, from 007

std::vector<uint8_t> vc2StoreIn(const juce::File& f) {
    Vc2PatchFile read;
    const auto bytes = fileBytesOf(f);
    return bytes && vc2PatchRead(bytes->data(), bytes->size(), read) ? read.store : std::vector<uint8_t>();
}

int storedIn(const juce::File& f, int id) { return xtStoreValue(vc2Store(), vc2StoreIn(f), id); }

void compareChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::Array<juce::File>& patches) {
    const juce::String level = vc2HostParamId(kTvaLevel, 0, 0);
    check(p.loadVc2Patch(patches[kBrowsed]), "the patch to edit should load");
    setParam(p, level, paramValue(p, level) == 1.0f ? 2.0f : 1.0f);
    const std::vector<uint8_t> edited = p.vc2Play().current();
    const juce::String name = p.vc2PatchName();
    Vc2Compare compare;
    for (const int other : { kFrom, kTo })
        check(compare.begin(p, patches[other]) && compare.on() && p.vc2Play().current() == vc2StoreIn(patches[other]),
              "Compare should play patch " + std::to_string(other + 1) + " as its file has it");
    check(!compare.begin(p, patches[kTo].getSiblingFile("none.p02")) && compare.with() == patches[kTo],
          "a file that isn't there shouldn't be compared with");
    compare.end(p);
    check(!compare.on() && p.vc2Play().current() == edited && p.vc2PatchName() == name,
          "Compare's end should give the edit back whole");
    compare.end(p);
    check(p.vc2Play().current() == edited, "Compare's end when it isn't on should do nothing");
}

void copyChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::Array<juce::File>& patches) {
    for (const auto& [id, value] : { std::pair { kSource, 3.0f }, { kSens, 21.0f }, { kSens2, -17.0f } })
        setParam(p, vc2HostParamId(id, 0, 0), value);
    std::vector<std::vector<uint8_t>> before;
    for (const juce::File& f : patches) before.push_back(fileBytesOf(f).value_or(std::vector<uint8_t>()));
    std::vector<int> dests;
    for (int k = kFrom; k <= kTo; ++k) dests.push_back(storedIn(patches[k], kDest));
    const std::vector<uint8_t> source = p.vc2Play().current();
    std::string why;
    check(copyVc2Controllers(p, vc2CopyRange(patches, kTo, kFrom), &why), "the copy should run: " + why);
    for (int k = kFrom; k <= kTo; ++k) {
        bool same = storedIn(patches[k], kDest) == dests[static_cast<size_t>(k - kFrom)];
        for (const int id : { kSource, kSens, kSens2 })
            same = same && storedIn(patches[k], id) == xtStoreValue(vc2Store(), source, id);
        check(same, "patch " + std::to_string(k + 1) + " should take the settings and keep its destination");
    }
    int moved = 0;
    for (int k = 0; k < patches.size(); ++k)
        moved += (k < kFrom || k > kTo) && fileBytesOf(patches[k]) != before[static_cast<size_t>(k)] ? 1 : 0;
    check(moved == 0, "no patch outside the range should move, not " + std::to_string(moved));
    check(p.vc2Play().current() == source, "the patch playing should go on as it was");
}

void factoryKept(TestChecks& check, VSynthEmuProcessor& p, const juce::File& bank) {
    const juce::File patch = projectAt(bank, "p02").patches[0];
    const auto was = fileBytesOf(patch);
    std::string why;
    check(!deleteVc2Patch(patch, &why) && patch.existsAsFile() && !why.empty(), "a factory patch shouldn't be deleted");
    check(!copyVc2Controllers(p, { patch }, &why), "nothing should be copied to a factory patch");
    check(was && fileBytesOf(patch) == was, "the factory patch's file should be as it was");
    check(!deleteVc2Patch(bank.getSiblingFile("none.p02"), &why), "a file that isn't there can't be deleted");
}

void manageRowChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::File& bank, const juce::File& own) {
    Vc2Compare compare;
    juce::Component owner;
    int told = 0;
    const auto rowsOf = [&](const juce::File& project) {
        const juce::Array<juce::File> patches = projectAt(project, "p02").patches;
        return vc2ManageRows({ p, compare, &owner, patches[0], patches, [&told] { ++told; } });
    };
    auto rows = rowsOf(own);
    check(rows.size() == 3 && rows[0].enabled && rows[1].enabled && rows[2].enabled && !rows[0].ticked,
          "a project's patch should have Compare, the copy and Delete");
    check(rows[0].under.size() == 128, "Compare should list the project's 128 patches");
    const auto factory = rowsOf(bank);
    check(factory[0].enabled && !factory[1].enabled && !factory[2].enabled,
          "a factory patch should have Compare alone");
    rows[0].under[5].act();
    rows = rowsOf(own);
    check(compare.on() && told == 1 && rows.size() == 4 && rows[1].under[5].ticked,
          "while comparing the patch compared should be ticked");
    check(!rows[2].enabled && !rows[3].enabled, "and no file should be changed until the edit is back");
    rows[0].act();
    check(!compare.on() && told == 2, "the first row should go back to the edit");
}
} // namespace

void vc2ManageChecks(TestChecks& check, const juce::File& rom, const juce::File& work) {
    VSynthEmuProcessor p(PluginMode::vc2);
    p.setRomFile(rom);
    const juce::File bank = factoryProject(PluginMode::vc2), own = work.getChildFile("Managed.vc2");
    const juce::Array<juce::File> factory = projectAt(bank, "p02").patches;
    ProjectSaved r;
    std::string why;
    check(p.loadVc2Patch(factory[kBrowsed]) && saveVc2Project(p, factory[kBrowsed], own, r, &why),
          "the project to manage should save: " + why);
    const juce::Array<juce::File> patches = projectAt(own, "p02").patches;
    if (patches.size() != factory.size()) return check(false, "the project to manage should have the bank's patches");
    compareChecks(check, p, patches);
    copyChecks(check, p, patches);
    factoryKept(check, p, bank);
    manageRowChecks(check, p, bank, own);
}
