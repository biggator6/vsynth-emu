// The LIBRARY page's edits (v612; research/UI_DESIGN.md {#library-page}, d-22): on two copies of the factory project in
// the test's own folder, each a pane, the rows read back after each edit by name: drops through the target column's
// own drop target with the description the source's list gives its drag; the keys through the list as the window
// offers them (to the focused component, then each parent); the row's menu and the question through the pane's hooks
#include "EditorLibraryTest.h"
#include "../Source/PluginProject.h"
#include "../Source/UiLook.h"
#include <ranges>

namespace {
using Mods = juce::ModifierKeys;
const Mods kCmd { Mods::commandModifier }, kMenu { Mods::rightButtonModifier }, kOption { Mods::altModifier };
constexpr XtEditKind kPatch = XtEditKind::patch, kWave = XtEditKind::wave;
} // namespace

// The helpers the page's checks share (EditorLibraryTest.h; v613: out of this file's own, for the file checks')
std::string nameAt(LibraryPane& pane, XtEditKind kind, int number) {
    const LibraryRow* r = pane.column(kind).rowOf(number);
    return r != nullptr && r->filled ? r->name : std::string();
}

std::vector<std::string> namesAt(LibraryPane& pane, XtEditKind kind, int first, int last) {
    std::vector<std::string> names;
    for (int number = first; number <= last; ++number) names.push_back(nameAt(pane, kind, number));
    return names;
}

// A copy of the factory project named `name` in `work`, its patches from `emptyFrom` on gone
juce::File projectCopy(const juce::File& work, const juce::String& name, int emptyFrom) {
    const juce::File copy = work.getChildFile(name);
    factoryProject(PluginMode::vsynth).copyDirectoryTo(copy);
    const juce::Array<juce::File> files = projectAt(copy, "p00").patches;
    for (int k = emptyFrom - 1; k < files.size(); ++k) files[k].deleteFile();
    return copy;
}

// A key pressed as the window offers it: to `focus`, then each parent until one takes it
bool keyIn(juce::Component& focus, const juce::KeyPress& key) {
    juce::Component* c = &focus;
    while (c != nullptr && !c->keyPressed(key)) c = c->getParentComponent();
    return c != nullptr;
}

// `source`'s selection dragged and dropped on `target`'s row `number`: at its middle over it, at its top edge before
// it; with Option or not.  Whether the target took the drag and drew where it would drop.
bool dropOn(LibraryColumn& target, LibraryColumn& source, int number, XtEditPlace where, bool option) {
    juce::ListBox& list = target.list();
    const int place = rowShowing(target, number);
    if (place < 0) return false;
    list.scrollToEnsureRowIsOnscreen(place);
    const auto row = list.getRowPosition(place, true).translated(list.getX(), list.getY());
    const juce::Point<int> at = where == XtEditPlace::over ? row.getCentre() : row.getTopLeft() + juce::Point { 20, 1 };
    juce::SparseSet<int> rows;
    for (int selected : source.selected()) rows.addRange({ selected - 1, selected });
    const juce::var description = source.list().getListBoxModel()->getDragSourceDescription(rows);
    const juce::DragAndDropTarget::SourceDetails details(description, &source.list(), at);
    if (description.isVoid() || !target.isInterestedInDragSource(details)) return false;
    target.itemDragMove(details);
    const bool drawn = target.hovered() && target.hovered()->number == number && target.hovered()->place == where;
    Mods::currentModifiers = option ? kOption : Mods {};
    target.itemDropped(details);
    Mods::currentModifiers = {};
    return drawn;
}

namespace {
const juce::KeyPress kUndoKey { 'z', kCmd, 0 };

// Within a pane a drag moves and Option copies; a drop on a held row asks first, and No leaves it
void moveChecks(SynthEditor& ed, LibraryPane& a, TestChecks& check) {
    LibraryColumn& patches = a.column(kPatch);
    const std::string third = nameAt(a, kPatch, 3), fourth = nameAt(a, kPatch, 4);
    check(pressRow(ed, patches, 3, {}) && !dropOn(a.column(kWave), patches, 900, XtEditPlace::over, false),
          "the wave column should take no patch's drag");
    check(pressRow(ed, patches, 3, {}) && dropOn(patches, patches, 511, XtEditPlace::over, false)
              && nameAt(a, kPatch, 511) == third && nameAt(a, kPatch, 3).empty() && undoOf(a).isEnabled(),
          "a drag of patch 003 onto the empty 511 should move it there");
    check(keyIn(patches.list(), kUndoKey) && nameAt(a, kPatch, 3) == third && nameAt(a, kPatch, 511).empty(),
          "Cmd-Z should take the move back");
    check(pressRow(ed, patches, 3, {}) && dropOn(patches, patches, 511, XtEditPlace::over, true)
              && nameAt(a, kPatch, 511) == third && nameAt(a, kPatch, 3) == third,
          "Option should copy patch 003 to 511");
    undoOf(a).onClick();
    check(nameAt(a, kPatch, 511).empty() && !undoOf(a).isEnabled(), "Undo's button should take the copy back");
    juce::String asked;
    bool reply = false;
    const auto asking = a.ask;
    a.ask = [&](const juce::String& question, const juce::String&, std::function<void(bool)> answer) {
        asked = question;
        answer(reply);
    };
    check(pressRow(ed, patches, 3, {}) && dropOn(patches, patches, 4, XtEditPlace::over, false)
              && asked.contains("004") && nameAt(a, kPatch, 4) == fourth && nameAt(a, kPatch, 3) == third,
          "a drop on patch 004, which holds a file, should ask first, and No leave both");
    reply = true;
    asked.clear();
    check(pressRow(ed, patches, 3, {}) && dropOn(patches, patches, 4, XtEditPlace::over, false) && asked.isNotEmpty()
              && nameAt(a, kPatch, 4) == third && nameAt(a, kPatch, 3).empty(),
          "Yes should put patch 003 over 004");
    a.undo();
    asked.clear();
    check(pressRow(ed, patches, 3, {}) && pressRow(ed, patches, 4, kCmd)
              && dropOn(patches, patches, 2, XtEditPlace::over, false) && asked == "Replace the file at 002?"
              && namesAt(a, kPatch, 2, 4) == std::vector<std::string> { third, fourth, {} },
          "patches 003 and 004 dropped over 002 should ask about 002 alone, and go up one");
    a.undo();
    a.ask = asking;
}

// A drop at a row's top inserts before it, the waves moved up and their patches following; several rows land at the
// next numbers in order, one Undo taking all back
void insertChecks(SynthEditor& ed, LibraryPane& a, TestChecks& check) {
    LibraryColumn& waves = a.column(kWave);
    const std::vector<std::string> before = namesAt(a, kWave, 1, 6);
    const std::set<int> secondsPlayers = libraryPartners(*a.project(), kWave, { 2 });
    check(pressRow(ed, waves, 5, {}) && dropOn(waves, waves, 2, XtEditPlace::before, false)
              && namesAt(a, kWave, 1, 6)
                     == std::vector { before[0], before[4], before[1], before[2], before[3], before[5] }
              && libraryPartners(*a.project(), kWave, { 3 }) == secondsPlayers,
          "wave 005 dropped at wave 002's top should go before it, 002 to 004 up one, their patches with them");
    a.undo();
    LibraryColumn& patches = a.column(kPatch);
    const std::vector<std::string> first = namesAt(a, kPatch, 1, 3);
    check(pressRow(ed, patches, 1, {}) && pressRow(ed, patches, 3, kCmd)
              && dropOn(patches, patches, 510, XtEditPlace::over, false)
              && namesAt(a, kPatch, 510, 511) == std::vector { first[0], first[2] }
              && namesAt(a, kPatch, 1, 3) == std::vector<std::string> { {}, first[1], {} },
          "patches 001 and 003 dropped on the empty 510 should land at 510 and 511 in order");
    check(keyIn(patches.list(), kUndoKey) && namesAt(a, kPatch, 1, 3) == first && nameAt(a, kPatch, 510).empty(),
          "one Undo should take the whole drop back");
}

// Whether `b`'s patch at `to` plays, OSC for OSC, waves named as those `a`'s patch at `from` plays, and plays some
bool broughtWithWaves(LibraryPane& a, int from, LibraryPane& b, int to) {
    const XtEditFile* theirs = a.project()->edit->at(kPatch, from);
    const XtEditFile* ours = b.project()->edit->at(kPatch, to);
    return theirs != nullptr && ours != nullptr && !theirs->refs.empty()
           && std::ranges::equal(theirs->refs, ours->refs, [&](const XtWaveRef& t, const XtWaveRef& o) {
                  return t.zone == o.zone && t.osc == o.osc && nameAt(a, kWave, t.wave) == nameAt(b, kWave, o.wave);
              });
}

// Between panes a drag copies, a patch with its waves, and Option moves
void paneChecks(SynthEditor& ed, LibraryPane& a, LibraryPane& b, TestChecks& check) {
    const auto plays = std::ranges::find_if(std::views::iota(1, kXtProjectPatches + 1), [&](int number) {
        const XtEditFile* f = a.project()->edit->at(kPatch, number);
        return f != nullptr && !f->refs.empty();
    });
    const int played = *plays, next = played + 1;
    const std::string name = nameAt(a, kPatch, played), nextName = nameAt(a, kPatch, next);
    check(pressRow(ed, a.column(kPatch), played, {})
              && dropOn(b.column(kPatch), a.column(kPatch), 505, XtEditPlace::over, false)
              && nameAt(b, kPatch, 505) == name && nameAt(a, kPatch, played) == name
              && broughtWithWaves(a, played, b, 505),
          "a drag of a patch into the other pane should copy it there with its waves");
    check(pressRow(ed, a.column(kPatch), next, {})
              && dropOn(b.column(kPatch), a.column(kPatch), 506, XtEditPlace::over, true)
              && nameAt(b, kPatch, 506) == nextName && nameAt(a, kPatch, next).empty() && undoOf(a).isEnabled(),
          "Option on a drag into the other pane should move the patch, its pane's Undo lit");
    a.undo();
}

// Delete, Rename by Return and by the row's menu (a refused name said), Select All; a double-click on an edited patch
void rowEditChecks(SynthEditor& ed, VSynthEmuProcessor& p, LibraryPane& a, TestChecks& check) {
    LibraryColumn& patches = a.column(kPatch);
    check(pressRow(ed, patches, 7, {}) && keyIn(patches.list(), juce::KeyPress(juce::KeyPress::deleteKey))
              && nameAt(a, kPatch, 7).empty(),
          "Delete should take patch 007 away");
    a.undo();
    const std::string eighth = nameAt(a, kPatch, 8);
    const bool opened = pressRow(ed, patches, 8, {}) && keyIn(patches.list(), juce::KeyPress(juce::KeyPress::returnKey))
                        && patches.renamer().isVisible() && patches.renamer().getText().toStdString() == eighth;
    patches.renamer().setText("Renamed 8");
    patches.renamer().onReturnKey();
    check(opened && nameAt(a, kPatch, 8) == "Renamed 8", "Return should rename patch 008 in an editor over its row");
    pressRow(ed, patches, 8, {});
    keyIn(patches.list(), juce::KeyPress(juce::KeyPress::returnKey));
    patches.renamer().setText("sl/ash");
    patches.renamer().onReturnKey();
    check(nameAt(a, kPatch, 8) == "Renamed 8" && a.line().colour == Look::warning && a.line().text.contains("sl/ash"),
          "a name a file can't hold should be refused and said on the title line");
    std::function<void(int)> chosen;
    bool renameOn = false, deleteOn = false;
    const auto showing = a.showMenu;
    a.showMenu = [&](const juce::PopupMenu& menu, juce::Component&, std::function<void(int)> pick) {
        for (juce::PopupMenu::MenuItemIterator item(menu); item.next();) {
            renameOn |= item.getItem().itemID == LibraryPane::kRenameItem && item.getItem().isEnabled;
            deleteOn |= item.getItem().itemID == LibraryPane::kDeleteItem && item.getItem().isEnabled;
        }
        chosen = std::move(pick);
    };
    const bool menu = pressRow(ed, patches, 9, kMenu) && chosen && renameOn && deleteOn;
    if (chosen) chosen(LibraryPane::kRenameItem);
    patches.renamer().setText("Menu 9");
    patches.renamer().onReturnKey();
    check(menu && nameAt(a, kPatch, 9) == "Menu 9", "the row's menu should offer Rename and Delete, and rename 009");
    chosen = {};
    if (pressRow(ed, patches, 10, kMenu) && chosen) chosen(LibraryPane::kDeleteItem);
    check(nameAt(a, kPatch, 10).empty(), "the row's menu's Delete should take patch 010 away");
    a.showMenu = showing;
    check(keyIn(a.column(kWave).list(), juce::KeyPress('a', kCmd, 0))
              && a.column(kWave).selected().size() == static_cast<size_t>(kXtProjectWaves),
          "Cmd-A should select every wave number");
    const juce::String playing = p.getPatchName();
    check(pressRow(ed, patches, 9, {}, true) && p.getPatchName() == playing
              && a.line().text.contains("patch 009 edited: plays once saved"),
          "a double-click on the renamed patch 009 should say it plays once saved, and play nothing");
}
// A patch whose wave was edited (deleted) said, not played; played once the edit is undone
void editedWaveChecks(SynthEditor& ed, VSynthEmuProcessor& p, LibraryPane& a, TestChecks& check) {
    const XtEditFile* first = a.project()->edit->at(kPatch, 1);
    if (first == nullptr || first->refs.empty()) {
        check(false, "the copy's patch 001 should play a wave");
        return;
    }
    const int wave = first->refs.front().wave;
    const juce::String playing = p.getPatchName();
    check(pressRow(ed, a.column(kWave), wave, {})
              && keyIn(a.column(kWave).list(), juce::KeyPress(juce::KeyPress::deleteKey))
              && pressRow(ed, a.column(kPatch), 1, {}, true) && p.getPatchName() == playing
              && a.line().text.contains("patch 001 edited: plays once saved"),
          "a double-click on patch 001 with a wave it plays deleted should say it plays once saved, and play nothing");
    a.undo();
    check(pressRow(ed, a.column(kPatch), 1, {}, true) && p.getPatchName() == juce::String(nameAt(a, kPatch, 1)),
          "with the delete undone, a double-click should play patch 001");
}
} // namespace

void libraryEditChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check) {
    LibraryPage* page = libraryPage(ed, check);
    if (page == nullptr) return;
    LibraryPane& a = page->pane(0);
    LibraryPane& b = page->pane(1);
    openRead(a, projectCopy(work, "Edit A.prj", 510));
    openRead(b, projectCopy(work, "Edit B.prj", 500));
    const bool both = a.project() && a.project()->edit && b.project() && b.project()->edit;
    check(both, "both copies should open");
    if (!both) return;
    moveChecks(ed, a, check);
    insertChecks(ed, a, check);
    paneChecks(ed, a, b, check);
    rowEditChecks(ed, p, a, check);
    libraryExchangeChecks(ed, a, check);   // v730
    libraryCategoryChecks(ed, a, check);   // v738
    editedWaveChecks(ed, p, a, check);
    libraryFileChecks(ed, p, a, b, work, check);   // v613
}
