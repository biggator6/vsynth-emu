// A LIBRARY pane's patch column by category: the box in its head, and which numbers its rows are (UiLibraryColumn.h,
// v738)
#include "UiLibraryColumn.h"
#include "XtPatchCategory.h"
#include <algorithm>
#include <numeric>

// Which numbers the rows show: every one, or the patches of the category chosen
void LibraryColumn::fillShown() {
    shown_.clear();
    if (project_ == nullptr || !project_->edit) return;
    const int item = kind_ == XtEditKind::patch ? categories_.getSelectedItemIndex() : 0;
    if (item > 0) {
        for (const LibraryRow& row : libraryRows(*project_, kind_))
            if (row.filled && row.category == item - 1) shown_.push_back(row.number);
        return;
    }
    shown_.resize(static_cast<size_t>(xtEditColumn(kind_).count));
    std::iota(shown_.begin(), shown_.end(), 1);
}

// The box's names, asked of the firmware once it is there; the page may be made before a ROM is chosen
void LibraryColumn::fillCategories() {
    if (kind_ != XtEditKind::patch) return;
    if (categoryNames_.empty() && project_ != nullptr && project_->edit) {
        categoryNames_ = xtPatchCategoryNames();
        categories_.addItem("All categories", 1);
        for (const std::string& name : categoryNames_) categories_.addItem(name, categories_.getNumItems() + 1);
        categories_.setSelectedItemIndex(0, juce::dontSendNotification);
    }
    categories_.setEnabled(project_ != nullptr && project_->edit.has_value());
}

void LibraryColumn::showCategory(std::optional<int> category) {
    categories_.setSelectedItemIndex(category ? *category + 1 : 0, juce::dontSendNotification);
    show(project_);
    if (onSelect) onSelect(kind_, {});   // the selection gone with the rows: its partners' lights too
}

std::optional<int> LibraryColumn::rowAt(int number) const {
    const auto at = std::ranges::find(shown_, number);
    if (at == shown_.end()) return std::nullopt;
    return static_cast<int>(at - shown_.begin());
}
