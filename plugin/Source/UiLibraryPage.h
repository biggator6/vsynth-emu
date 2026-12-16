#pragma once
// D's LIBRARY page (v611; research/UI_DESIGN.md {#library-page}, research/LIBRARIAN_PLAN.md step 5): the V-Synth
// Librarian's project windows as panes, kLibraryPanes of them side by side, each made from its index by one class
// (UiLibraryPane.h).  A selection is in one column of one pane at a time: a pane's clears the others'.  The panes open
// their projects the first time the page shows, so an editor that never shows it reads none: each the folder the
// session kept for it, or its home (the first the project of the patch browsed, the factory project when none; the
// others none).  The instrument's alone (d-26).  It holds the drags of a column's selection (v612), within a pane and
// between them.
#include "PluginProcessor.h"
#include "UiLibraryPane.h"
#include <memory>
#include <vector>

class LibraryPage : public juce::Component, public juce::DragAndDropContainer {
public:
    explicit LibraryPage(VSynthEmuProcessor& p);
    LibraryPane& pane(int pane) { return *panes_[static_cast<size_t>(pane)]; }
    // The folder a pane opens first: the session's, or its home
    juce::File firstFolder(int pane) const;
    void resized() override;
    void visibilityChanged() override;

private:
    // `act` done to each pane but `pane` (a selection clears theirs; v613: a Save has them read its folder again)
    void others(int pane, const std::function<void(LibraryPane&)>& act);
    VSynthEmuProcessor& processor_;
    std::vector<std::unique_ptr<LibraryPane>> panes_;
    bool opened_ = false;
};
