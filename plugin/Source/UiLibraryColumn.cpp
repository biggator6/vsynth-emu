// A LIBRARY pane's column (UiLibraryColumn.h; v611)
#include "UiLibraryColumn.h"
#include "UiLook.h"
#include "UiParts.h"
#include <cstdio>

namespace {
constexpr int kBarW = 3;             // the selected row's bar in the accent, at its left
constexpr float kMarkHalf = 3.5f;    // the played mark's half height, a ▶ as the Librarian's arrow
constexpr int kNameGap = 4;

juce::String numberText(int number) {
    char digits[8];
    std::snprintf(digits, sizeof digits, "%03d", number);
    return digits;
}
}

LibraryColumn::LibraryColumn(XtEditKind kind) : kind_(kind) {
    list_.setModel(this);
    list_.setRowHeight(kRowH);
    list_.setMultipleSelectionEnabled(true);
    list_.setColour(juce::ListBox::backgroundColourId, Look::field);
    list_.setOutlineThickness(0);
    list_.setTitle(juce::String(xtEditColumn(kind).folder).toLowerCase() + " column");
    addAndMakeVisible(list_);
    renamer_.setFont(Look::sans(11.0f));
    renamer_.setColour(juce::TextEditor::backgroundColourId, Look::field);
    renamer_.setColour(juce::TextEditor::textColourId, Look::text);
    renamer_.setColour(juce::TextEditor::focusedOutlineColourId, Look::accent);
    renamer_.onReturnKey = [this] {
        const int number = renaming_;
        const juce::String name = renamer_.getText();
        endRename();
        if (onRename && number > 0) onRename(number, name);
    };
    renamer_.onEscapeKey = [this] { endRename(); };
    renamer_.onFocusLost = [this] { endRename(); };
    addChildComponent(renamer_);
}

LibraryColumn::~LibraryColumn() {
    list_.setModel(nullptr);
}

void LibraryColumn::show(const LibraryProject* project) {
    project_ = project;
    endRename();
    hover_.reset();
    lit_.clear();
    clearSelection();
    list_.updateContent();
    list_.repaint();
    repaint();
}

std::vector<int> LibraryColumn::selected() const {
    std::vector<int> numbers;
    const juce::SparseSet<int> rows = list_.getSelectedRows();
    for (int k = 0; k < rows.size(); ++k) numbers.push_back(rows[k] + 1);
    return numbers;
}

void LibraryColumn::clearSelection() {
    quiet_ = true;
    list_.deselectAllRows();
    quiet_ = false;
}

void LibraryColumn::light(std::set<int> numbers) {
    lit_ = std::move(numbers);
    list_.repaint();
}

const LibraryRow* LibraryColumn::rowOf(int number) const {
    if (project_ == nullptr || !project_->edit) return nullptr;
    const std::vector<LibraryRow>& rows = libraryRows(*project_, kind_);
    if (number < 1 || static_cast<size_t>(number) > rows.size()) return nullptr;
    return &rows[static_cast<size_t>(number - 1)];
}

int LibraryColumn::getNumRows() {
    return project_ != nullptr && project_->edit ? xtEditColumn(kind_).count : 0;
}

void LibraryColumn::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) {
    if (const LibraryRow* r = rowOf(row + 1))
        paintLibraryRow(g, { 0, 0, width, height }, *r, { selected, lit_.contains(r->number) });
}

void paintLibraryRow(juce::Graphics& g, juce::Rectangle<int> area, const LibraryRow& r, LibraryRowLook look) {
    constexpr int kMarkX = LibraryRowLook::kMarkX, kNumberX = LibraryRowLook::kNumberX;
    constexpr int kNumberW = LibraryRowLook::kNumberW;
    const int height = area.getHeight();
    if (look.selected) {
        Ui::fill(g, area, Look::divider);
        Ui::fill(g, area.withWidth(kBarW), Look::accent);
    } else if (look.lit) {
        Ui::fill(g, area, Look::raised);
    }
    if (r.played) {
        const float mid = (float)height / 2.0f;
        juce::Path mark;
        mark.addTriangle((float)kMarkX - kMarkHalf, mid - kMarkHalf, (float)kMarkX - kMarkHalf, mid + kMarkHalf,
                         (float)kMarkX + kMarkHalf, mid);
        Ui::fillPath(g, mark, Look::accent);
    }
    Ui::drawText(g, numberText(r.number), { kNumberX, 0, kNumberW, height },
                 { Look::mono(11.0f), r.filled ? Look::label : Look::dim });
    if (!r.filled) return;
    const juce::String name = juce::String(r.link ? "*" : "") + juce::String(r.name);
    Ui::drawText(g, name, area.withLeft(kNumberX + kNumberW + kNameGap).withTrimmedRight(kNameGap),
                 { Look::sans(11.0f), Look::text });
}

void LibraryColumn::selectedRowsChanged(int) {
    if (!quiet_ && onSelect) onSelect(kind_, selected());
}

void LibraryColumn::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) {
    if (onDouble && rowOf(row + 1) != nullptr) onDouble(row + 1);
}

void LibraryColumn::paint(juce::Graphics& g) {
    const auto head = getLocalBounds().removeFromTop(kHeadH);
    const XtEditColumn& column = xtEditColumn(kind_);
    Ui::drawText(g, juce::String(column.folder).toUpperCase(), head, { Look::sans(11.0f, "Bold", 0.1f), Look::label });
    if (project_ == nullptr || !project_->edit) return;
    const juce::String count = juce::String(libraryFilled(*project_, kind_)) + " of " + juce::String(column.count);
    Ui::drawText(g, count, head, { Look::sans(11.0f), Look::muted, juce::Justification::centredRight });
}

void LibraryColumn::resized() {
    list_.setBounds(getLocalBounds().withTrimmedTop(kHeadH));
}
