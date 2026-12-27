#pragma once
// A LIBRARY pane's column (v611; research/UI_DESIGN.md {#library-page}): the patch or the wave column of a project, a
// row for every number in order, drawn only while in sight (a ListBox), each its number and name, an empty number dim
// with none, a wave some patch plays marked before its number and a link to a preset wave with a '*' before its name
// (the V-Synth Librarian's marks, its manual 3-1); over it the column's name and how many numbers hold a file.  A
// click selects, Shift a run, Cmd one more or one less; a selection is said (onSelect), and the pane lights its partners
// in the other column (light).  A double-click is said too (onDouble).  It scrolls by itself (d-19).
// Its edits (v612; UiLibraryColumnEdit.cpp): a selection dragged (the ListBox's drag, to the page's container) and a
// drop on a column of its kind (a DragAndDropTarget: on a row over it, at a row's top or bottom edge before it or the
// next, drawn while the drag is over it), Delete and Return (the ListBox's keys), Cmd-A (the ListBox's, selecting
// every row), a menu on a row; each said to the pane, which makes it.  Rename's editor over the row's name.
// The patch column's categories (v738; UiLibraryColumnFilter.cpp): each patch's at its row's right, and a box in the
// head that shows one category's patches alone, their numbers their own; a row is then not its number less one.
#include "PluginLibrary.h"
#include "UiAsk.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <optional>
#include <set>
#include <vector>

// A row as a column draws it, the VC-2's WAVES page's too (v811): chosen, or lit as another column's partner
struct LibraryRowLook {
    // Where a row draws its played mark and its number: the mark's middle, the number from its left
    static constexpr int kMarkX = 8, kNumberX = 16, kNumberW = 30;
    bool selected = false, lit = false;
    juce::String category {};   // a patch's (v738), at the row's right
};
void paintLibraryRow(juce::Graphics& g, juce::Rectangle<int> area, const LibraryRow& r, const LibraryRowLook& look);

class LibraryColumn : public juce::Component, public juce::DragAndDropTarget, private juce::ListBoxModel {
public:
    explicit LibraryColumn(XtEditKind kind);
    ~LibraryColumn() override;
    LibraryColumn(const LibraryColumn&) = delete;
    LibraryColumn& operator=(const LibraryColumn&) = delete;

    XtEditKind kind() const { return kind_; }
    // The project's rows shown, none for no project; the selection and the lights cleared
    void show(const LibraryProject* project);
    // The numbers selected, in order; and the selection cleared, unsaid
    std::vector<int> selected() const;
    void clearSelection();
    // The partners of the other column's selection, lit
    void light(std::set<int> numbers);
    const std::set<int>& lit() const { return lit_; }
    // The row a number shows, as it is drawn; none past the column or with no project
    const LibraryRow* rowOf(int number) const;
    juce::ListBox& list() { return list_; }
    // The category's patches shown alone, or every number; its box; and the numbers in the rows, in order
    void showCategory(std::optional<int> category);
    juce::ComboBox& categories() { return categories_; }
    const std::vector<int>& shown() const { return shown_; }

    // Where a drop at `y` (this column's) lands: the number, over its file or before it; none off the rows
    struct DropPoint {
        int number = 0;
        XtEditPlace place = XtEditPlace::over;
    };
    std::optional<DropPoint> dropAt(int y) const;
    const std::optional<DropPoint>& hovered() const { return hover_; }
    // Rename's editor over a number's row, its name in it, focused; and the editor
    void beginRename(int number);
    juce::TextEditor& renamer() { return renamer_; }

    std::function<void(XtEditKind, const std::vector<int>&)> onSelect;
    std::function<void(int number)> onDouble;
    std::function<void(LibraryColumn& source, DropPoint, bool option)> onDrop;
    std::function<void(const std::vector<int>&)> onDelete;
    std::function<void(int number, const juce::String& name)> onRename;
    std::function<void(int number)> onMenu;

    static constexpr int kRowH = 18, kHeadH = 20;
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragMove(const SourceDetails&) override;
    void itemDragExit(const SourceDetails&) override;
    void itemDropped(const SourceDetails&) override;

private:
    int getNumRows() override;
    std::optional<int> rowAt(int number) const;   // where a number is shown, none while its row isn't
    void fillShown();
    void fillCategories();
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged(int lastRowSelected) override;
    void listBoxItemClicked(int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    juce::var getDragSourceDescription(const juce::SparseSet<int>& rows) override;
    void deleteKeyPressed(int lastRowSelected) override;
    void returnKeyPressed(int lastRowSelected) override;

    XtEditKind kind_;
    const LibraryProject* project_ = nullptr;
    std::set<int> lit_;
    bool quiet_ = false;   // a selection changed by the pane, not the user's: unsaid
    std::optional<DropPoint> hover_;
    Ui::Renamer renamer_;
    int renaming_ = 0;     // the number Rename's editor is over, or was last
    juce::ListBox list_;
    std::vector<int> shown_;
    juce::ComboBox categories_;   // the patch column's: All, then the sixteen
    std::vector<std::string> categoryNames_;
};
