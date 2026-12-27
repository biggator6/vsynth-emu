// The categories on the editor (v738; research/UI_DESIGN.md {#patch-category}).  The patch box's menu, on
// TestCategories.h's project: Category ticks the playing patch's and gives it another; Browse category leaves that
// one's patches alone in the menu, the arrows and the line; in Rhythm mode neither is there.
// The LIBRARY page: its box shows one category's patches alone, a row pressed, dropped on and renamed by its
// own number; the row menu's Category gives every patch chosen one, one Undo taking it back.
#include "EditorLibraryTest.h"
#include "TestCategories.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginPatchCategory.h"
#include "../Source/UiPatchBox.h"
#include "../Source/UiPatchCopy.h"
#include <utility>

namespace {
using Mods = juce::ModifierKeys;
using MenuItem = juce::PopupMenu::Item;
constexpr XtEditKind kPatch = XtEditKind::patch;
constexpr int kOther = 12;

std::vector<MenuItem> wholeItems(const juce::PopupMenu& menu) {
    std::vector<MenuItem> all;
    for (juce::PopupMenu::MenuItemIterator item(menu); item.next();) all.push_back(item.getItem());
    return all;
}

// A submenu's items by its name, none where the menu has none of it or it is grey
std::vector<MenuItem> subItems(const juce::PopupMenu& menu, const juce::String& name) {
    const auto items = wholeItems(menu);
    const auto at = std::ranges::find(items, name, &MenuItem::text);
    if (at == items.end() || at->subMenu == nullptr || !at->isEnabled) return {};
    return wholeItems(*at->subMenu);
}

int tickedIn(const std::vector<MenuItem>& items) {
    const auto at = std::ranges::find(items, true, &MenuItem::isTicked);
    return static_cast<int>(at - items.begin());
}

// The patches the box's menu lists, by their places from 1
std::vector<int> patchPlaces(PatchBox& box) {
    std::vector<int> places;
    for (const MenuItem& item : wholeItems(box.projectMenu()))
        if (item.itemID > 0 && item.action == nullptr && item.subMenu == nullptr) places.push_back(item.itemID);
    return places;
}
} // namespace

void categoryBoxChecks(LayoutCheck& l, VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work,
                       TestChecks& check) {
    PatchBox* box = l.firstOf<PatchBox>([](PatchBox&) { return true; });
    juce::Button* next = l.buttonOf("next patch");
    const ProjectPatches from = projectAt(writeCategoryProject(rom, work.getChildFile("BoxCategory.prj")), "p00");
    if (!box || !next || from.patches.isEmpty()) return check(false, "the patch box and a project of categories");
    browsePatch(p, from.patches[0]);
    box->refresh();
    const auto gives = subItems(box->projectMenu(), "Category");
    check(gives.size() == (size_t)kXtPatchCategories && tickedIn(gives) == kGiven[0], "the patch's own ticked");
    if (gives.size() != (size_t)kXtPatchCategories) return;
    gives[kOther].action();
    check(PluginPatchCategory::playing(p) == kOther && tickedIn(subItems(box->projectMenu(), "Category")) == kOther,
          "and another given");
    const auto shows = subItems(box->projectMenu(), "Browse category");
    check(shows.size() == (size_t)kXtPatchCategories + 1 && tickedIn(shows) == 0, "every category browsed at first");
    check(patchPlaces(*box).size() == kGiven.size(), "the menu then lists the whole project");
    shows[kThree + 1].action();
    check(tickedIn(subItems(box->projectMenu(), "Browse category")) == kThree + 1, "the one browsed by ticked");
    check(patchPlaces(*box) == std::vector<int> { 1, 3, 5 }, "the menu should list its patches alone");
    next->onClick();
    const juce::String third = p.apvts.state["patchFile"].toString();
    check(third == from.patches[2].getFullPathName() && next->getTooltip().endsWith(", 2 of 3"),
          "▶ should go to the next of them: " + next->getTooltip().toStdString());
    check(encodesDone(p), "its waves");
    ListedProject filtered = listedProject(from);
    listCategory(filtered, kThree);
    PatchCopyView copy(p, filtered, nullptr);
    const juce::ComboBox& source = copy.box(PatchCopyView::kFrom);
    check(source.isItemEnabled(source.getItemId(2)), "the copy window should offer another category's patch");
    writeTestFile(from.patches[2], *fileBytesOf(from.patches[1]));   // the one browsed, now of another category
    box->followSaved(from.patches[2]);
    check(patchPlaces(*box) == std::vector<int> { 1, 5 }, "a patch saved as another's should leave the menu");
    box->showCategory(std::nullopt);
    check(next->getTooltip().endsWith(", 3 of 6"), "All again: " + next->getTooltip().toStdString());
    std::string why;
    const ProjectPatches kits = projectAt(work.getChildFile("BoxKits.prj"), "p00");
    check(PluginKits::load(p, kits, 1, &why) && encodesDone(p), "a kit: " + why);
    box->refresh();
    const auto ofKits = wholeItems(box->projectMenu());
    const auto named = [&ofKits](const char* text) {
        return std::ranges::find(ofKits, juce::String(text), &MenuItem::text) != ofKits.end();
    };
    check(!named("Category") && !named("Browse category"), "a kit's menu should have no category, nor one to browse");
    check(p.loadPatch(from.patches[0]) && encodesDone(p), "a patch again");
    box->refresh();
}

namespace {
// The row's menu as it opened last: its categories, whether Rename is lit, what a choice does
struct RowMenu {
    std::vector<MenuItem> each;
    bool renames = false;
    std::function<void(int)> chosen;
};

// The page's box on category kOther, which patches `first` and `second` are of
void onlyShown(SynthEditor& ed, LibraryPane& a, int first, int second, const RowMenu& menu,
               TestChecks& check) {
    LibraryColumn& patches = a.column(kPatch);
    patches.categories().setSelectedItemIndex(kOther + 1, juce::sendNotificationSync);
    std::vector<int> want;
    for (const LibraryRow& row : libraryRows(*a.project(), kPatch))
        if (row.filled && row.category == kOther) want.push_back(row.number);
    check(patches.shown() == want && patches.list().getListBoxModel()->getNumRows() == (int)want.size(),
          "the box should show its patches alone");
    check(pressRow(ed, patches, second, {}) && patches.selected() == std::vector<int> { second },
          "a row pressed should be its own number");
    check(!a.column(XtEditKind::wave).lit().empty(), "its waves lit");
    pressRow(ed, patches, second, Mods { Mods::rightButtonModifier });
    check(menu.renames, "its menu should be that number's");
    int played = 0;
    const auto playing = std::exchange(patches.onDouble, [&played](int number) { played = number; });
    pressRow(ed, patches, second, {}, true);
    patches.onDouble = playing;
    check(played == second, "a double-click should play that number, not " + std::to_string(played));
    patches.showCategory(kOther);
    check(a.column(XtEditKind::wave).lit().empty() && patches.selected().empty(), "shown again, none chosen or lit");
    const std::string moved = nameAt(a, kPatch, second);
    const bool dropped = pressRow(ed, patches, second, {})
                         && dropOn(patches, patches, first, XtEditPlace::before, false);
    check(dropped && nameAt(a, kPatch, first) == moved, "a drop there should go by the number of the row under it");
    a.undo();
    patches.beginRename(second);
    check(patches.renamer().isVisible() && patches.renamer().getText().toStdString() == moved, "and Rename");
    patches.categories().setSelectedItemIndex(0, juce::sendNotificationSync);
    check((int)patches.shown().size() == kXtProjectPatches, "every number again");
}
} // namespace

void libraryCategoryChecks(SynthEditor& ed, LibraryPane& a, TestChecks& check) {
    constexpr int kFirst = 2, kSecond = 5;
    LibraryColumn& patches = a.column(kPatch);
    const auto categoryAt = [&](int number) { return patches.rowOf(number)->category; };
    const int firstWas = categoryAt(kFirst), secondWas = categoryAt(kSecond);
    const auto showing = a.showMenu;
    RowMenu menu;
    a.showMenu = [&menu](const juce::PopupMenu& opened, juce::Component&, std::function<void(int)> pick) {
        const auto items = wholeItems(opened);
        menu = { subItems(opened, "Category"), items.front().isEnabled, std::move(pick) };
    };
    const Mods menuOf { Mods::rightButtonModifier };
    pressRow(ed, patches, kFirst, {});
    pressRow(ed, patches, kFirst, menuOf);
    check(menu.each.size() == (size_t)kXtPatchCategories && tickedIn(menu.each) == firstWas,
          "the row menu ticks its own");
    pressRow(ed, patches, kSecond, Mods { Mods::commandModifier });
    pressRow(ed, patches, kSecond, menuOf);
    if (menu.each.empty()) return check(false, "the row menu should have the categories for two patches");
    check(firstWas != secondWas && tickedIn(menu.each) == kXtPatchCategories, "two of different ones, none ticked");
    const int edits = a.project()->edit->edits();
    menu.chosen(menu.each[kOther].itemID);
    check(a.project()->edit->edits() == edits + 1, "given to both, one edit to undo");
    menu.chosen(menu.each[kOther].itemID);   // given again, no edit: the one Undo below takes the first back
    check(categoryAt(kFirst) == kOther && categoryAt(kSecond) == kOther, "both should be given the one chosen");
    onlyShown(ed, a, kFirst, kSecond, menu, check);
    a.undo();
    check(categoryAt(kFirst) == firstWas && categoryAt(kSecond) == secondWas, "one Undo should take both back");
    a.showMenu = showing;
}
