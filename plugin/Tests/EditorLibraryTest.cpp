// The LIBRARY page (v611; research/UI_DESIGN.md {#library-page}): on a copy of the factory project less its patch 002,
// read apart by the model's own reads of the folder (xtProjectRead, xtProjectReadAllRefs), as the page should list it
#include "EditorLibraryTest.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginProject.h"
#include "../Source/UiLook.h"
#include <set>
#include <string_view>

LibraryPage* libraryPage(SynthEditor& ed, TestChecks& check) {
    const auto at = std::ranges::find(Blocks::kPages, std::string_view("LIBRARY"),
                                      [](const char* name) { return std::string_view(name); });
    if (at == Blocks::kPages.end()) {
        check(false, "the instrument should have a LIBRARY page");
        return nullptr;
    }
    return shownPage<LibraryPage>(ed, static_cast<int>(at - Blocks::kPages.begin()), check);
}

void openRead(LibraryPane& pane, const juce::File& folder) {
    pane.open(folder);
    pane.waitForRead();
}

int rowShowing(const LibraryColumn& column, int number) {
    const std::vector<int>& shown = column.shown();
    const auto at = std::ranges::find(shown, number);
    return at == shown.end() ? -1 : static_cast<int>(at - shown.begin());
}

bool pressRow(SynthEditor& ed, LibraryColumn& column, int number, juce::ModifierKeys mods, bool twice) {
    juce::ListBox& list = column.list();
    const int place = rowShowing(column, number);
    if (place < 0) return false;
    list.scrollToEnsureRowIsOnscreen(place);
    const auto mid = list.getRowPosition(place, true).getCentre();
    juce::Component& drawing = ed.drawing();
    juce::Component* row = drawing.getComponentAt(drawing.getLocalPoint(&list, mid));
    if (row == nullptr || !list.isParentOf(row)) return false;
    const auto at = row->getLocalPoint(&list, mid).toFloat();
    const juce::MouseEvent e = LayoutCheck::mouseAt(*row, at, at, mods);
    row->mouseDown(e);
    row->mouseUp(e);
    if (twice) row->mouseDoubleClick(e);
    return true;
}

namespace {

using Mods = juce::ModifierKeys;
const Mods kShift { Mods::shiftModifier }, kCmd { Mods::commandModifier };

// Whether a row's played mark is drawn in the accent where the column draws it
bool markDrawn(LibraryColumn& column, int number) {
    juce::ListBox& list = column.list();
    list.scrollToEnsureRowIsOnscreen(number - 1);
    const auto row = list.getRowPosition(number - 1, true);
    const juce::Image shot = list.createComponentSnapshot(list.getLocalBounds());
    return drawnIn(shot, { (float)LibraryRowLook::kMarkX, (float)row.getCentreY() }, Look::accent);
}

// The waves the model's read says some of `patches` play
std::set<int> wavesPlayed(const XtProject& read, std::initializer_list<int> patches) {
    std::set<int> waves;
    for (int patch : patches)
        if (const XtProjectPatch* p = xtProjectPatchAt(read, patch))
            for (const XtWaveRef& ref : p->refs) waves.insert(ref.wave);
    return waves;
}

// How many rows a column's list has
int listedRows(LibraryColumn& column) {
    return column.list().getListBoxModel() ? column.list().getListBoxModel()->getNumRows() : 0;
}

// Every number's row as the model reads the folder: its name, whether it holds a file, a wave's marks; and a played
// wave's mark drawn, an unplayed one's not
void rowChecks(LibraryPane& pane, const XtProject& read, TestChecks& check) {
    LibraryColumn& patches = pane.column(XtEditKind::patch);
    LibraryColumn& waves = pane.column(XtEditKind::wave);
    check(listedRows(patches) == kXtProjectPatches && listedRows(waves) == kXtProjectWaves,
          "a pane should list 512 patch numbers and 999 wave numbers");
    int unlike = 0, unplayed = 0, played = 0;
    for (int n = 1; n <= kXtProjectPatches; ++n) {
        const XtProjectPatch* want = xtProjectPatchAt(read, n);
        const LibraryRow* got = patches.rowOf(n);
        unlike += got == nullptr || got->filled != (want != nullptr) || (want && got->name != want->name);
    }
    for (int n = 1; n <= kXtProjectWaves; ++n) {
        const XtProjectWave* want = xtProjectWaveAt(read, n);
        const LibraryRow* got = waves.rowOf(n);
        const bool plays = !xtProjectPlayers(read, n).empty();
        unlike += got == nullptr || got->filled != (want != nullptr) || got->played != plays
                  || (want && (got->name != want->record || got->link != (want->kind == XtWaveKind::link)));
        if (want && !plays && unplayed == 0) unplayed = n;
        if (plays && played == 0) played = n;
    }
    check(unlike == 0, std::to_string(unlike) + " rows unlike the model's read of the folder");
    check(patches.rowOf(2) && !patches.rowOf(2)->filled && patches.rowOf(2)->name.empty(),
          "patch 002, taken away, should be an empty number with no name");
    check(played > 0 && unplayed > 0 && markDrawn(waves, played) && !markDrawn(waves, unplayed),
          "a wave a patch plays should have its mark drawn, and a wave none plays none");
}

// A click, Shift and Cmd as said, each selection's partners lit in the other column; a wave's players lit
void selectChecks(SynthEditor& ed, LibraryPane& pane, const XtProject& read, TestChecks& check) {
    LibraryColumn& patches = pane.column(XtEditKind::patch);
    LibraryColumn& waves = pane.column(XtEditKind::wave);
    const bool pressed = pressRow(ed, patches, 1, {});
    check(pressed && patches.selected() == std::vector<int> { 1 } && waves.lit() == wavesPlayed(read, { 1 }),
          "a click on patch 001 should select it and light the waves it plays");
    check(pressRow(ed, patches, 4, kShift) && patches.selected() == std::vector<int> { 1, 2, 3, 4 }
              && waves.lit() == wavesPlayed(read, { 1, 3, 4 }),
          "Shift on patch 004 should select 001 to 004 and light their waves");
    check(pressRow(ed, patches, 3, kCmd) && patches.selected() == std::vector<int> { 1, 2, 4 }
              && waves.lit() == wavesPlayed(read, { 1, 4 }),
          "Cmd on patch 003 should take it out of the selection and its waves out of the light");
    const int wave = *wavesPlayed(read, { 1 }).begin();
    const std::vector<int> players = xtProjectPlayers(read, wave);
    check(pressRow(ed, waves, wave, {}) && patches.selected().empty() && waves.lit().empty()
              && patches.lit() == std::set<int>(players.begin(), players.end()),
          "a click on a wave should clear the patches' selection and light the patches that play it");
}

// A project the XT's load refuses, and a folder that isn't one, said on the title line with nothing listed
void refusedChecks(LibraryPane& pane, const juce::File& work, TestChecks& check) {
    const juce::File refused = work.getChildFile("Refused.prj"), other = work.getChildFile("Not a project");
    refused.getChildFile("Patch").createDirectory();
    refused.getChildFile("Wave").createDirectory();
    refused.getChildFile("Wave").getChildFile("001 empty.wav").create();
    other.createDirectory();
    other.getChildFile("notes.txt").replaceWithText("not a project");
    for (const auto& [folder, why] : { std::pair { refused, "the XT's load stops at Wave/001 empty.wav" },
                                       std::pair { other, "not a V-Synth project" } }) {
        openRead(pane, folder);
        const LibraryPane::Line said = pane.line();
        check(said.colour == Look::warning && said.text.contains(why)
                  && listedRows(pane.column(XtEditKind::patch)) == 0,
              folder.getFileName().toStdString() + " should be said in the warning colour and list nothing");
    }
}

}

void libraryChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    const juce::File copy = work.getChildFile("Library Test.prj");
    check(factoryProject(PluginMode::vsynth).copyDirectoryTo(copy), "the factory project should copy");
    const juce::Array<juce::File> files = projectAt(copy, "p00").patches;
    check(files.size() > 2 && files[1].deleteFile(), "the copy's patch 002 should go");
    XtProject read = xtProjectRead(XtProjectFolder(copy.getFullPathName().toStdString()));
    xtProjectReadAllRefs(XtProjectFolder(copy.getFullPathName().toStdString()), read);
    LibraryPage* page = libraryPage(ed, check);
    if (page == nullptr) return;
    LibraryPane& first = page->pane(0);
    first.waitForRead();   // its home's, read since the page first showed (the walk over every page)
    openRead(first, copy);
    check(first.line().text == copy.getFileName() && first.line().colour == Look::text,
          "the first pane should list the copy, named on its title line");
    rowChecks(first, read, check);
    selectChecks(ed, first, read, check);
    LibraryPane& second = page->pane(1);
    openRead(second, copy);
    check(pressRow(ed, second.column(XtEditKind::wave), 1, {}) && first.column(XtEditKind::patch).lit().empty()
              && first.column(XtEditKind::wave).selected().empty(),
          "a selection in the second pane should clear the first pane's, and its lights");
    const juce::File third = copy.getChildFile("Patch").getChildFile(files[2].getFileName());
    const juce::String browsed = modePatches(PluginMode::vsynth).browsedKey;
    check(pressRow(ed, first.column(XtEditKind::patch), 3, {}, true)
              && p.getPatchName() == juce::String(read.patches[1].name)
              && p.apvts.state[juce::Identifier(browsed)].toString() == third.getFullPathName(),
          "a double-click on patch 003 should play it and the patch box browse it");
    refusedChecks(second, work, check);
    const LibraryPage fresh(p);
    check(fresh.firstFolder(0) == copy && fresh.firstFolder(1) == work.getChildFile("Not a project"),
          "a new page should open each pane on the folder the session keeps for it");
    for (int pane = 0; pane < kLibraryPanes; ++pane) p.apvts.state.removeProperty(libraryPaneKey(pane), nullptr);
    check(fresh.firstFolder(0) == copy && fresh.firstFolder(1) == juce::File(),
          "with none kept, the first pane should open the browsed patch's project and the second none");
    libraryEditChecks(ed, p, work, check);   // v612
}

void noLibrary(SynthEditor& vc2, TestChecks& check) {
    check(LayoutCheck::allOf<LibraryPage>(vc2.drawing()).empty(), "the VC-2's editor should have no LIBRARY page");
}
