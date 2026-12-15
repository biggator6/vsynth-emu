#pragma once
// A LIBRARY pane's column (v611; research/UI_DESIGN.md {#library-page}): the patch or the wave column of a project, a
// row for every number in order, drawn only while in sight (a ListBox), each its number and name, an empty number dim
// with none, a wave some patch plays marked before its number and a link to a preset wave with a '*' before its name
// (the V-Synth Librarian's marks, its manual 3-1); over it the column's name and how many numbers hold a file.  A
// click selects, Shift a run, Cmd one more or one less; a selection is said (onSelect), and the pane lights its partners
// in the other column (light).  A double-click is said too (onDouble).  It scrolls by itself (d-19).
#include "PluginLibrary.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <set>
#include <vector>

class LibraryColumn : public juce::Component, private juce::ListBoxModel {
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

    std::function<void(XtEditKind, const std::vector<int>&)> onSelect;
    std::function<void(int number)> onDouble;

    static constexpr int kRowH = 18, kHeadH = 20;
    // Where a row draws its played mark and its number: the mark's middle, the number from its left
    static constexpr int kMarkX = 8, kNumberX = 16, kNumberW = 30;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    int getNumRows() override;
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged(int lastRowSelected) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    XtEditKind kind_;
    const LibraryProject* project_ = nullptr;
    std::set<int> lit_;
    bool quiet_ = false;   // a selection changed by the pane, not the user's: unsaid
    juce::ListBox list_;
};
