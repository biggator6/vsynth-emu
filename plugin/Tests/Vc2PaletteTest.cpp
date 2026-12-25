// The VC-2's Patch Palette in the plugin (v814; PluginVc2Palette.h), VSynthEmuArpPluginTest's part for it, on the disk
// image's Internal.vc2 in the test's own folder.  A new session has the factory's and saves none; one registered comes
// back with a session, and a state with none gives the factory's; an entry follows its slot when the file is renamed; a
// project saved has the session's entries of its own patches at their slots, says how many it left out, and moves
// nothing else of its file; one saved from what a session starts with keeps its own; and a project's is read only when
// asked, a folder with none changing nothing.
#include "TestControls.h"
#include "TestKept.h"
#include "TestPatches.h"
#include "Vc2PatchPluginTest.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginVc2Project.h"

namespace {
constexpr size_t kRegistered = 41, kElsewhere = 7, kEmptied = 12, kFactoryPatches = 64;
constexpr int kPatchAt = 99, kMic = 5;

PluginVc2Palette& paletteOf(VSynthEmuProcessor& p) { return p.vc2Play().palette(); }

std::optional<Vc2PaletteKept> paletteIn(const juce::File& project) {
    return keptIn<Vc2PaletteKept>(project.getChildFile(kVc2PaletteFile), vc2PaletteRead);
}

void factorysPalette(TestChecks& check, VSynthEmuProcessor& p, const ProjectPatches& bank) {
    const PluginVc2Palette::Now n = paletteOf(p).now();
    check(n.ready && !n.own, "a new session's palette should be the factory's");
    bool alike = true;   // the image's: the bank's first 64 in their order, each with the first mic setting
    for (size_t k = 0; k < kFactoryPatches; ++k)
        alike = alike && PluginVc2Palette::there(n.all[k].patch) == bank.patches[static_cast<int>(k)]
                && n.all[k].mic == 1;
    check(alike, "the factory's palette should be its bank's first 64 patches");
    juce::ValueTree state("S");
    paletteOf(p).toState(state);
    check(state.getNumProperties() == 0, "a session whose palette nobody touched shouldn't hold one");
}

void registered(TestChecks& check, VSynthEmuProcessor& p, const ProjectPatches& bank) {
    const PluginVc2Palette::Now was = paletteOf(p).now();
    paletteOf(p).put(kRegistered, was.all[kRegistered]);
    check(!paletteOf(p).now().own, "an entry put as it was shouldn't make the palette the session's");
    paletteOf(p).put(kRegistered, { bank.patches[kPatchAt], 99 });
    const PluginVc2Palette::Now n = paletteOf(p).now();
    check(n.own && n.seq != was.seq && n.all[kRegistered].patch == bank.patches[kPatchAt]
              && n.all[kRegistered].mic == 8,
          "an entry registered should be the session's, a mic setting past the last at the last");
    paletteOf(p).put(kRegistered, { bank.patches[kPatchAt], kMic });
    paletteOf(p).put(kEmptied, {});
    PluginVc2Palette::Favourites rest = paletteOf(p).now().all;
    for (const size_t at : { kRegistered, kEmptied }) rest[at] = was.all[at];
    check(rest == was.all, "and the other entries as they were");
}

void paletteSession(TestChecks& check, VSynthEmuProcessor& p, const juce::MemoryBlock& older,
                    const PluginVc2Palette::Favourites& factory) {
    juce::MemoryBlock state;
    p.getStateInformation(state);
    const PluginVc2Palette::Favourites mine = paletteOf(p).now().all;
    VSynthEmuProcessor back(PluginMode::vc2);
    for (const bool withOne : { true, false }) {
        const juce::MemoryBlock& from = withOne ? state : older;
        back.setStateInformation(from.getData(), static_cast<int>(from.getSize()));
        back.vc2Play().tick();
        const PluginVc2Palette::Now n = paletteOf(back).now();
        check(n.own == withOne && n.all == (withOne ? mine : factory),
              withOne ? "a session should bring its palette back" : "a session with none should have the factory's");
    }
}

void renamedFound(TestChecks& check, const ProjectPatches& bank, const juce::File& work) {
    const juce::File folder = work.getChildFile("Renamed").getChildFile("Patch");
    const juce::File was = folder.getChildFile("007 Before.p02"), is = folder.getChildFile("007 After.p02");
    const bool made = folder.createDirectory().wasOk() && bank.patches[0].copyFileTo(is);
    check(made && PluginVc2Palette::there(was) == is, "an entry should follow its slot when its file is renamed");
    check(PluginVc2Palette::there(folder.getChildFile("008 Gone.p02")) == juce::File(),
          "an entry whose slot has no patch should have none");
    check(PluginVc2Palette::there(juce::File()) == juce::File(), "nor should an empty one");
}

// What the project saved should have: the factory's, but for the entries this test puts
Vc2PaletteKept wanted(const ProjectPatches& bank) {
    Vc2PaletteKept want = paletteIn(bank.project).value_or(Vc2PaletteKept {});
    want[kRegistered] = { kPatchAt + 1, kMic };
    want[kEmptied] = {};
    want[kElsewhere] = { 0, 2 };   // not the project's own third, though its slot is
    return want;
}

void paletteSaved(TestChecks& check, VSynthEmuProcessor& p, const ProjectPatches& bank, const juce::File& work) {
    const juce::File patch = bank.patches[2], saved = work.getChildFile("Palette.vc2");
    const juce::File other = work.getChildFile("Elsewhere").getChildFile("003 Mine.p02");
    check(other.getParentDirectory().createDirectory().wasOk() && patch.copyFileTo(other), "no patch elsewhere");
    paletteOf(p).put(kElsewhere, { other, 2 });
    ProjectSaved r;
    std::string why;
    const Vc2PaletteKept want = wanted(bank);
    check(p.loadVc2Patch(patch) && saveVc2Project(p, patch, saved, r, &why), "the project should save: " + why);
    check(paletteIn(saved) == want, "a project saved should have the palette's entries of its own patches");
    check(r.outside == 1, "and one left out said, not " + std::to_string(r.outside));
    const juce::File was = bank.project.getChildFile(kVc2PaletteFile), is = saved.getChildFile(kVc2PaletteFile);
    check(onlyKeptMoved<Vc2PaletteKept>(was, is, vc2PaletteRead, vc2PalettePut), "and nothing else of its file moved");
    // From the project saved, the palette still on the first's files: the same patches by their names
    const juce::File from = projectAt(saved, "p02").patches[2], again = work.getChildFile("PaletteAgain.vc2");
    check(saveVc2Project(p, from, again, r, &why) && paletteIn(again) == want && r.outside == 1,
          "a project saved from a saved one should keep its entries: " + why);
}

void paletteAsked(TestChecks& check, VSynthEmuProcessor& p, const ProjectPatches& bank, const juce::File& work) {
    std::string why;
    const juce::File saved = work.getChildFile("Palette.vc2");
    const ProjectPatches in = projectAt(saved, "p02");
    const PluginVc2Palette::Favourites mine = paletteOf(p).now().all;
    const bool none = !paletteOf(p).readProject(work, &why) && why.find(kVc2PaletteFile) != std::string::npos;
    check(none && paletteOf(p).now().all == mine, "a folder without one should say so and change nothing");
    check(paletteOf(p).readProject(saved, &why), "a project's palette should read: " + why);
    const PluginVc2Palette::Now n = paletteOf(p).now();
    check(n.own && PluginVc2Palette::there(n.all[kRegistered].patch) == in.patches[kPatchAt]
              && n.all[kRegistered].mic == kMic,
          "and its entries be that project's patches");
    check(n.all[kElsewhere].patch == juce::File(), "an empty one empty");

    VSynthEmuProcessor starting(PluginMode::vc2);
    starting.vc2Play().tick();
    ProjectSaved r;
    const juce::File kept = work.getChildFile("PaletteKept.vc2"), from = in.patches[2];
    const bool again = starting.loadVc2Patch(from) && saveVc2Project(starting, from, kept, r, &why);
    check(again && paletteIn(kept) == wanted(bank),
          "a project saved from what a session starts with should keep its own: " + why);
    check(!paletteOf(starting).now().own && r.outside == 0, "and browsing it shouldn't have taken its palette up");
}
} // namespace

void vc2PaletteChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work) {
    const ProjectPatches bank = projectAt(factoryProject(PluginMode::vc2), "p02");
    factorysPalette(check, p, bank);
    const PluginVc2Palette::Favourites factory = paletteOf(p).now().all;
    juce::MemoryBlock older;
    p.getStateInformation(older);
    registered(check, p, bank);
    paletteSession(check, p, older, factory);
    renamedFound(check, bank, work);
    paletteSaved(check, p, bank, work);
    paletteAsked(check, p, bank, work);
}
