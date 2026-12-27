// A LIBRARY pane's edits: a drop, Delete, Rename, the row's menu and Undo (UiLibraryPane.h, v612)
#include "UiLibraryPane.h"
#include "PluginFactoryBank.h"
#include "UiPatchCategory.h"
#include <algorithm>
#include <iterator>

namespace {
constexpr int kNumberDigits = 3;

// The numbers of `numbers` that hold a file in `project`'s `kind` column
std::vector<int> heldOf(const LibraryProject& project, XtEditKind kind, const std::vector<int>& numbers) {
    std::vector<int> held;
    std::ranges::copy_if(numbers, std::back_inserter(held),
                         [&](int number) { return project.edit && project.edit->at(kind, number) != nullptr; });
    return held;
}

juce::String numbersText(const std::vector<int>& numbers) {
    juce::StringArray said;
    for (int number : numbers) said.add(juce::String(number).paddedLeft('0', kNumberDigits));
    return said.joinIntoString(", ");
}

// What a drop over files asks
juce::String replaceQuestion(const std::vector<int>& over) {
    if (over.size() == 1) return "Replace the file at " + numbersText(over) + "?";
    return "Replace the " + juce::String(static_cast<int>(over.size())) + " files at " + numbersText(over) + "?";
}


void showByPopup(const juce::PopupMenu& menu, juce::Component& target, std::function<void(int)> chosen) {
    juce::PopupMenu shown = menu;
    shown.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&target), std::move(chosen));
}
} // namespace

void LibraryPane::wireEdits() {
    ask = Ui::askByAlert;
    showMenu = showByPopup;
    for (auto& c : columns_) {
        LibraryColumn& made = *c;
        made.onDrop = [this](LibraryColumn& source, LibraryColumn::DropPoint at, bool option) {
            dropped(source, at, option);
        };
        made.onDelete = [this, &made](const std::vector<int>& numbers) { remove(made.kind(), numbers); };
        made.onRename = [this, &made](int number, const juce::String& name) { rename(made.kind(), number, name); };
        made.onMenu = [this, &made](int number) { menu(made, number); };
    }
}

void LibraryPane::dropped(LibraryColumn& source, LibraryColumn::DropPoint at, bool option) {
    LibraryPane* from = source.findParentComponentOfClass<LibraryPane>();
    if (from == nullptr || project_ == nullptr || from->project_ == nullptr) return;
    const LibraryDrop drop { source.kind(), heldOf(*from->project_, source.kind(), source.selected()), at.number,
                             at.place, option };
    if (drop.numbers.empty()) return;
    const std::vector<int> over = libraryOverwrites(*project_, *from->project_, drop);
    if (over.empty()) {
        make(*from, drop);
        return;
    }
    juce::Component::SafePointer<LibraryPane> self(this), safeFrom(from);
    ask(replaceQuestion(over), "Replace", [self, safeFrom, drop](bool yes) {
        if (yes && self != nullptr && safeFrom != nullptr) self->make(*safeFrom, drop);
    });
}

void LibraryPane::make(LibraryPane& from, const LibraryDrop& drop) {
    if (project_ == nullptr || from.project_ == nullptr) return;
    std::string why;
    const bool took = libraryDrop(*project_, *from.project_, drop, &why);
    if (&from != this) from.edited({});
    edited(took ? std::string() : why);
}

void LibraryPane::remove(XtEditKind kind, const std::vector<int>& numbers) {
    const std::vector<int> held = project_ != nullptr ? heldOf(*project_, kind, numbers) : std::vector<int> {};
    if (held.empty()) return;
    std::string why;
    edited(libraryRemove(*project_, kind, held, &why) ? std::string() : why);
}

void LibraryPane::rename(XtEditKind kind, int number, const juce::String& name) {
    if (project_ == nullptr) return;
    std::string why;
    if (libraryRename(*project_, kind, number, name.toStdString(), &why)) edited({});
    else edited("\"" + name.toStdString() + "\" not taken: " + why);
}

void LibraryPane::menu(LibraryColumn& column, int number) {
    const std::vector<int> held = project_ != nullptr ? heldOf(*project_, column.kind(), column.selected())
                                                      : std::vector<int> {};
    const std::vector<int> chosen = column.selected();   // v730: Exchange's two numbers, one of which may be empty
    struct Row {
        int id;
        const char* name;
        bool lit;
        std::function<void(LibraryPane&, LibraryColumn&)> act;
    };
    const std::vector<Row> rows {
        { kRenameItem, "Rename", held == std::vector<int> { number },
          [number](LibraryPane&, LibraryColumn& c) { c.beginRename(number); } },
        { kDeleteItem, "Delete", !held.empty(),
          [held](LibraryPane& p, LibraryColumn& c) { p.remove(c.kind(), held); } },
        { kExchangeItem, "Exchange", chosen.size() == 2 && !held.empty(),
          [chosen](LibraryPane& p, LibraryColumn& c) { p.swapFiles(c.kind(), chosen); } },
    };
    juce::PopupMenu items;
    for (const Row& row : rows) items.addItem(row.id, row.name, row.lit);
    if (column.kind() == XtEditKind::patch) addCategories(items, held);
    juce::Component::SafePointer<LibraryPane> self(this);
    juce::Component::SafePointer<LibraryColumn> safe(&column);
    showMenu(items, column, [self, safe, rows, held](int item) {
        if (self != nullptr && item >= kCategoryItem) return self->categorize(held, item - kCategoryItem);
        const auto row = std::ranges::find(rows, item, &Row::id);
        if (self != nullptr && safe != nullptr && row != rows.end()) row->act(*self, *safe);
    });
}

// Category, its sixteen: the one every patch chosen has ticked
void LibraryPane::addCategories(juce::PopupMenu& menu, const std::vector<int>& held) const {
    std::set<int> theirs;
    for (const int number : held)
        theirs.insert(libraryRows(*project_, XtEditKind::patch)[(size_t)number - 1].category);
    const auto ticked = theirs.size() == 1 ? std::optional<int>(*theirs.begin()) : std::nullopt;
    const auto each = categoryMenu(ticked, [](juce::PopupMenu::Item& item, int category) {
        item.itemID = kCategoryItem + category;
    });
    menu.addSubMenu("Category", each, !held.empty());
}

void LibraryPane::categorize(const std::vector<int>& numbers, int category) {
    if (project_ == nullptr) return;
    std::string why;
    edited(libraryCategorize(*project_, numbers, category, &why) ? std::string() : why);
}

void LibraryPane::swapFiles(XtEditKind kind, const std::vector<int>& two) {
    if (project_ == nullptr) return;
    std::string why;
    edited(libraryExchange(*project_, kind, two, &why) ? std::string() : why);
}

void LibraryPane::play(int number) {
    if (project_ == nullptr) return;
    std::string why;
    if (const auto file = libraryPatchFile(*project_, number, &why)) browsePatch(processor_, *file);
    else if (!why.empty()) say("patch " + numbersText({ number }).toStdString() + " " + why);
}

void LibraryPane::undo() {
    if (project_ != nullptr && libraryUndo(*project_)) edited({});
}

bool LibraryPane::keyPressed(const juce::KeyPress& key) {
    if (key != juce::KeyPress('z', juce::ModifierKeys::commandModifier, 0)) return false;
    undo();
    return true;
}

void LibraryPane::say(const std::string& said) {
    said_ = said;
    repaint();
}

void LibraryPane::edited(const std::string& said) {
    for (auto& c : columns_) c->show(project_.get());
    lightTools();
    say(said);
}
