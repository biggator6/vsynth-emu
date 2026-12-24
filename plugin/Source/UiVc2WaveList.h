#pragma once
// The WAVES page's list (v811; research/UI_DESIGN_VC2.md, "WAVES"): the session's 127 Wave Numbers in order, each drawn
// as the LIBRARY page draws its waves (paintLibraryRow): its name, dim and nameless where it's empty, a '*' before a
// link to one of the factory's, and a mark before a number an OSC of the patch is on.  A click chooses one; Return or a
// double-click asks to hear it, Delete to delete it.
#include "PluginLibrary.h"
#include "Vc2WaveLibrary.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <set>
#include <vector>

class Vc2WaveList final : public juce::Component, private juce::ListBoxModel {
public:
    Vc2WaveList();
    ~Vc2WaveList() override;
    Vc2WaveList(const Vc2WaveList&) = delete;
    Vc2WaveList& operator=(const Vc2WaveList&) = delete;
    // The library's rows, `played` the numbers the patch's OSCs are on; false, and nothing drawn again, when neither moved
    bool show(const Vc2WaveLibrary& library, const std::set<int>& played);
    void choose(int number);   // its row chosen and in sight, onChoose told when it was another
    int chosen() const;
    const LibraryRow& rowOf(int number) const { return rows_[(size_t)(number - 1)]; }
    juce::ListBox& list() { return list_; }

    std::function<void(int number)> onChoose, onHear, onDelete;
    void resized() override;

private:
    int getNumRows() override;
    void paintListBoxItem(int row, juce::Graphics&, int width, int height, bool selected) override;
    void selectedRowsChanged(int last) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override;
    void returnKeyPressed(int last) override;
    void deleteKeyPressed(int last) override;
    std::vector<LibraryRow> rows_;
    juce::ListBox list_;
};
