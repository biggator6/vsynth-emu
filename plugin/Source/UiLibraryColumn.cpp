// A LIBRARY pane's column (UiLibraryColumn.h; v611)
#include "UiLibraryColumn.h"
#include "UiLook.h"
#include "UiParts.h"
#include <cstdio>

namespace {
constexpr int kBarW = 3;             // the selected row's bar in the accent, at its left
constexpr float kMarkHalf = 3.5f;    // the played mark's half height, a ▶ as the Librarian's arrow
constexpr int kNameGap = 4;
constexpr int kCategoryW = 104;      // a patch's category, at its row's right (v738)
constexpr int kHeadNameW = 56, kBoxW = 128;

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
    renamer_.onName = [this](const juce::String& name) {
        if (onRename) onRename(renaming_, name);
    };
    addChildComponent(renamer_);
    categories_.getProperties().set(Look::editorsOwn, true);   // the page's own, no parameter's
    categories_.setTitle("category shown");
    categories_.onChange = [this] {
        const int item = categories_.getSelectedItemIndex();
        showCategory(item > 0 ? std::optional<int>(item - 1) : std::nullopt);
    };
    if (kind == XtEditKind::patch) addAndMakeVisible(categories_);
}

LibraryColumn::~LibraryColumn() {
    list_.setModel(nullptr);
}

void LibraryColumn::show(const LibraryProject* project) {
    project_ = project;
    renamer_.setVisible(false);
    hover_.reset();
    lit_.clear();
    clearSelection();
    fillCategories();
    fillShown();
    list_.updateContent();
    list_.repaint();
    repaint();
}

std::vector<int> LibraryColumn::selected() const {
    std::vector<int> numbers;
    const juce::SparseSet<int> rows = list_.getSelectedRows();
    for (int k = 0; k < rows.size(); ++k) numbers.push_back(shown_[(size_t)rows[k]]);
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
    return static_cast<int>(shown_.size());
}

void LibraryColumn::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) {
    const LibraryRow* r = row < getNumRows() ? rowOf(shown_[(size_t)row]) : nullptr;
    if (r == nullptr) return;
    LibraryRowLook look { selected, lit_.contains(r->number), {} };
    if (r->category > 0 && static_cast<size_t>(r->category) < categoryNames_.size())
        look.category = juce::String(categoryNames_[(size_t)r->category]);
    paintLibraryRow(g, { 0, 0, width, height }, *r, look);
}

void paintLibraryRow(juce::Graphics& g, juce::Rectangle<int> area, const LibraryRow& r, const LibraryRowLook& look) {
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
    auto words = area.withLeft(kNumberX + kNumberW + kNameGap).withTrimmedRight(kNameGap);
    if (look.category.isNotEmpty())
        Ui::drawText(g, look.category, words.removeFromRight(kCategoryW),
                     { Look::sans(10.0f), Look::muted, juce::Justification::centredRight });
    Ui::drawText(g, name, words, { Look::sans(11.0f), Look::text });
}

void LibraryColumn::selectedRowsChanged(int) {
    if (!quiet_ && onSelect) onSelect(kind_, selected());
}

void LibraryColumn::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) {
    if (onDouble && row < getNumRows()) onDouble(shown_[(size_t)row]);
}

void LibraryColumn::paint(juce::Graphics& g) {
    const auto head = getLocalBounds().removeFromTop(kHeadH);
    const XtEditColumn& column = xtEditColumn(kind_);
    Ui::drawText(g, juce::String(column.folder).toUpperCase(), head, { Look::sans(11.0f, "Bold", 0.1f), Look::label });
    if (project_ == nullptr || !project_->edit) return;
    const bool one = static_cast<int>(shown_.size()) < column.count;   // one category's, every one of them a patch
    const int filled = one ? static_cast<int>(shown_.size()) : libraryFilled(*project_, kind_);
    const juce::String count = juce::String(filled) + " of " + juce::String(column.count);
    Ui::drawText(g, count, head, { Look::sans(11.0f), Look::muted, juce::Justification::centredRight });
}

void LibraryColumn::resized() {
    list_.setBounds(getLocalBounds().withTrimmedTop(kHeadH));
    categories_.setBounds(getLocalBounds().removeFromTop(kHeadH - 2).withTrimmedLeft(kHeadNameW).withWidth(kBoxW));
}
