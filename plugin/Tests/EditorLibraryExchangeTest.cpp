// The LIBRARY page's Exchange (v730; research/UI_DESIGN.md {#library-page}), by the row's menu as EditorLibraryEditTest's
// other checks open it: lit for two numbers with a file among them and no other selection; two waves in each other's
// place, their patches following, one Undo; a patch and an empty number, the patch moved
#include "EditorLibraryTest.h"
#include <optional>

namespace {
using Mods = juce::ModifierKeys;
const Mods kCmd { Mods::commandModifier }, kMenu { Mods::rightButtonModifier };
constexpr XtEditKind kPatch = XtEditKind::patch, kWave = XtEditKind::wave;
constexpr int kOne = 2, kOther = 5, kEmpty = 511;

// The pane's menu caught as it opens: whether Exchange is lit in it, and what choosing an item does
struct MenuSeen {
    std::optional<bool> lit;
    std::function<void(int)> chosen;
    void catchFrom(LibraryPane& pane) {
        pane.showMenu = [this](const juce::PopupMenu& menu, juce::Component&, std::function<void(int)> pick) {
            lit.reset();
            for (juce::PopupMenu::MenuItemIterator item(menu); item.next();)
                if (item.getItem().itemID == LibraryPane::kExchangeItem) lit = item.getItem().isEnabled;
            chosen = std::move(pick);
        };
    }
};
} // namespace

void libraryExchangeChecks(SynthEditor& ed, LibraryPane& a, TestChecks& check) {
    const auto showing = a.showMenu;
    MenuSeen menu;
    menu.catchFrom(a);
    // The numbers selected, the menu asked for on the last: whether Exchange is lit there
    const auto litFor = [&](XtEditKind kind, const std::vector<int>& numbers) {
        for (const int number : numbers)
            pressRow(ed, a.column(kind), number, number == numbers.front() ? Mods {} : kCmd);
        pressRow(ed, a.column(kind), numbers.back(), kMenu);
        return menu.lit.value_or(false);
    };
    check(!litFor(kWave, { kOne }) && !litFor(kWave, { kOne, kOther, kOther + 1 })
              && !litFor(kPatch, { kEmpty - 1, kEmpty }),
          "Exchange should be dark for one number, three, or two empty ones");
    const std::string one = nameAt(a, kWave, kOne), other = nameAt(a, kWave, kOther);
    const std::set<int> players = libraryPartners(*a.project(), kWave, { kOne });
    check(litFor(kWave, { kOne, kOther }), "Exchange should be lit for two waves");
    menu.chosen(LibraryPane::kExchangeItem);
    check(nameAt(a, kWave, kOne) == other && nameAt(a, kWave, kOther) == one
              && libraryPartners(*a.project(), kWave, { kOther }) == players,
          "Exchange should put waves 002 and 005 in each other's place, their patches with them");
    a.undo();
    check(nameAt(a, kWave, kOne) == one && nameAt(a, kWave, kOther) == other, "one Undo should take Exchange back");
    const std::string patch = nameAt(a, kPatch, kOne);
    check(litFor(kPatch, { kOne, kEmpty }), "Exchange should be lit for a patch and an empty number");
    menu.chosen(LibraryPane::kExchangeItem);
    check(nameAt(a, kPatch, kEmpty) == patch && nameAt(a, kPatch, kOne).empty(),
          "Exchange with an empty number should move the patch there");
    a.undo();
    a.showMenu = showing;
}
