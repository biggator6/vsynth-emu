// A patch's Category through the processor (v738; HARDWARE_FIRMWARE.md {#patch-category}; xt_files checks its reading
// and setting against the XT's own windows).  The patch playing has its file's; one given changes that alone, the file a
// save writes otherwise the same byte for byte, the values shown as they were; a save and a session keep it, and the
// category browsed by.  With none playing, and in a Rhythm Kit, there is none to give.  A project browsed by one: its
// patches alone there, the steps from one to the next past the others, the line's count theirs.
// Run by VSynthEmuArpPluginTest last, or alone (`VSynthEmuArpPluginTest rom category`).
#include "KitPluginTest.h"
#include "TestCategories.h"
#include "TestKitKeys.h"
#include "../Source/PluginPatchCategory.h"
#include "../Source/PluginPatchSave.h"
#include "../Source/UiPatchList.h"

namespace {
constexpr int kOther = 12;

// What plays as a save would write it
std::vector<uint8_t> fileNow(const VSynthEmuProcessor& p) {
    std::vector<uint8_t> file;
    patchFileOf(p, p.getPatchName(), file);
    return file;
}

int categoryIn(const std::vector<uint8_t>& file) { return xtPatchCategoryOfFile(file.data(), file.size()); }

void givenAndKept(TestChecks& check, const juce::File& rom, const ProjectPatches& from) {
    const Processor p = newProcessor(rom);
    std::string why;
    check(!PluginPatchCategory::playing(*p) && !PluginPatchCategory::give(*p, kOther, &why) && !why.empty(),
          "with no patch there is no category to give, and it says so");
    check(p->loadPatch(from.patches[0]) && encodesDone(*p), "the patch should load");
    check(PluginPatchCategory::playing(*p) == kGiven[0], "the patch's own category");
    const std::vector<uint8_t> before = fileNow(*p);
    const XtSynth::Controls was = p->currentControls();
    check(PluginPatchCategory::give(*p, kOther, &why) && PluginPatchCategory::playing(*p) == kOther, "given: " + why);
    check(categoryIn(fileNow(*p)) == kOther && categoryIn(before) == kGiven[0], "a save should write the one given");
    check(p->currentControls() == was, "no value heard should move");
    PluginPatchCategory::show(*p, kThree);
    juce::MemoryBlock session;
    p->getStateInformation(session);
    const Processor again = restored(check, rom, session);
    check(PluginPatchCategory::playing(*again) == kOther, "a session should keep the one given");
    check(PluginPatchCategory::shown(*again) == kThree, "and the one browsed by");
    PluginPatchCategory::show(*again, std::nullopt);
    check(!PluginPatchCategory::shown(*again), "every one browsed again");
    check(PluginPatchCategory::give(*p, kGiven[0], &why) && fileNow(*p) == before,
          "its own given back, the file should be the one before");
}

void kitGivenNone(TestChecks& check, const juce::File& rom, const ProjectPatches& kits) {
    const Processor p = newProcessor(rom);
    std::string why;
    check(PluginKits::load(*p, kits, 1, &why) && encodesDone(*p), "a kit should load: " + why);
    check(!PluginPatchCategory::playing(*p) && !PluginPatchCategory::give(*p, kOther), "a kit is given none");
}

void browsedBy(TestChecks& check, const ProjectPatches& from) {
    const PatchLister& list = patchLister(false);
    ListedProject b = listedProject(from);
    listCategory(b, kThree);
    for (int i = 0; i < (int)kGiven.size(); ++i)
        check(list.here(b, i) == (kGiven[(size_t)i] == kThree), "patch " + std::to_string(i + 1) + " there");
    const std::optional<int> second = patchToward(list, b, 0, 1);
    check(second == 2 && patchToward(list, b, second, 1) == kThirdOfThree, "▶ should pass over the others");
    check(!patchToward(list, b, kThirdOfThree, 1) && patchToward(list, b, kThirdOfThree, -1) == second, "and ◀");
    const std::vector<std::string> names = xtPatchCategoryNames();
    check(names[0] == "No Assign" && names[kThree] == "Pad/Strings" && names[9] == "Melodic Sequence"
              && names[10] == "Rhythmic Sequence" && names[11] == "Arpeggio", "[MAN p. 62] the names");
    const std::string name = names[kThree], project = from.project.getFileName().toStdString();
    check(list.where(b, kThirdOfThree) == juce::String(project + ", " + name + ", 3 of 3"), "the third of three");
    check(list.where(b, 1) == juce::String(project + ", " + name + ", 3 patches"), "another's playing: the count");
    listCategory(b, std::nullopt);
    check(list.here(b, 1) && list.where(b, 1) == juce::String(project + ", 2 of 6"), "and every one again");
}
} // namespace

int categoryTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "category" };
    const Processor romIn = newProcessor(rom);   // whose firmware the project's patches are written by
    const ProjectPatches from = projectAt(writeCategoryProject(rom, work.getChildFile("Category.prj")), "p00");
    check(from.patches.size() == (int)kGiven.size(), "a project of patches of categories");
    if (from.patches.size() != (int)kGiven.size()) return check.summary();
    givenAndKept(check, rom, from);
    kitGivenNone(check, rom, projectAt(writeKitProject(rom, work.getChildFile("CategoryKits.prj")), "p00"));
    browsedBy(check, from);
    return check.summary();
}
