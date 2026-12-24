// A LIBRARY pane's column: its drop, its keys, its menu and Rename's editor (UiLibraryColumn.h, v612)
#include "UiLibraryColumn.h"
#include "UiLook.h"
#include "UiParts.h"

namespace {
constexpr int kEdge = 5;          // a drop this near a row's top goes before it, near its bottom before the next
constexpr int kLineH = 2;         // the line a drop between rows draws
constexpr float kOutlineW = 1.5f; // the outline a drop over a row draws

// The column a drag came from: its list's
LibraryColumn* draggedFrom(const juce::DragAndDropTarget::SourceDetails& details) {
    juce::Component* from = details.sourceComponent.get();
    return from != nullptr ? from->findParentComponentOfClass<LibraryColumn>() : nullptr;
}
} // namespace

std::optional<LibraryColumn::DropPoint> LibraryColumn::dropAt(int y) const {
    const int count = xtEditColumn(kind_).count;
    const int inList = y - list_.getY();
    const int row = list_.getRowContainingPosition(0, inList);
    if (project_ == nullptr || !project_->edit || row < 0 || row >= count) return std::nullopt;
    const int within = inList - list_.getRowPosition(row, true).getY();
    if (within < kEdge) return DropPoint { row + 1, XtEditPlace::before };
    if (within >= kRowH - kEdge && row + 1 < count) return DropPoint { row + 2, XtEditPlace::before };
    return DropPoint { row + 1, XtEditPlace::over };
}

bool LibraryColumn::isInterestedInDragSource(const SourceDetails& details) {
    const LibraryColumn* source = draggedFrom(details);
    return source != nullptr && source->kind() == kind_ && project_ != nullptr && project_->edit.has_value();
}

void LibraryColumn::itemDragMove(const SourceDetails& details) {
    hover_ = dropAt(details.localPosition.y);
    repaint();
}

void LibraryColumn::itemDragExit(const SourceDetails&) {
    hover_.reset();
    repaint();
}

void LibraryColumn::itemDropped(const SourceDetails& details) {
    const auto point = dropAt(details.localPosition.y);
    hover_.reset();
    repaint();
    LibraryColumn* source = draggedFrom(details);
    if (point && source != nullptr && onDrop) onDrop(*source, *point, juce::ModifierKeys::currentModifiers.isAltDown());
}

// Where a drag over the column would drop: an outline over the row it goes over, or a line at the top of the row it
// goes before
void LibraryColumn::paintOverChildren(juce::Graphics& g) {
    if (!hover_) return;
    const auto row = list_.getRowPosition(hover_->number - 1, true).translated(list_.getX(), list_.getY());
    if (hover_->place == XtEditPlace::before) {
        Ui::fill(g, row.withHeight(kLineH), Look::accent);
        return;
    }
    g.setColour(Look::accent);
    g.drawRect(row.toFloat(), kOutlineW);
}

juce::var LibraryColumn::getDragSourceDescription(const juce::SparseSet<int>& rows) {
    if (project_ == nullptr || !project_->edit || rows.isEmpty()) return {};
    return juce::String(xtEditColumn(kind_).folder);
}

void LibraryColumn::deleteKeyPressed(int) {
    if (onDelete) onDelete(selected());
}

void LibraryColumn::returnKeyPressed(int) {
    if (const std::vector<int> numbers = selected(); numbers.size() == 1) beginRename(numbers.front());
}

void LibraryColumn::listBoxItemClicked(int row, const juce::MouseEvent& e) {
    if (e.mods.isPopupMenu() && onMenu) onMenu(row + 1);
}

void LibraryColumn::beginRename(int number) {
    const LibraryRow* r = rowOf(number);
    if (r == nullptr || !r->filled) return;
    renaming_ = number;
    list_.scrollToEnsureRowIsOnscreen(number - 1);
    const auto row = list_.getRowPosition(number - 1, true).translated(list_.getX(), list_.getY());
    renamer_.setBounds(row.withTrimmedLeft(LibraryRowLook::kNumberX + LibraryRowLook::kNumberW));
    renamer_.setText(juce::String(r->name), juce::dontSendNotification);
    renamer_.setVisible(true);
    if (renamer_.isShowing()) renamer_.grabKeyboardFocus();
    renamer_.selectAll();
}

void LibraryColumn::endRename() {
    renaming_ = 0;
    renamer_.setVisible(false);
}
