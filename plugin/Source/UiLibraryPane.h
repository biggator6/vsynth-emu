#pragma once
// A LIBRARY pane (v611; research/UI_DESIGN.md {#library-page}): one project, as a card: on its title line Open… (a
// project's folder), the project's name ("read only" for the factory project, d-25; "Reading…" while it is read; why
// it isn't listed, in the warning colour) and its waves' size at the right; under it the patch column and the wave
// column (UiLibraryColumn.h).  A project is read off the message thread (libraryOpen) and taken when it is done.  A
// selection in one column lights its partners in the other and clears that column's; a double-click on a patch plays it
// as Browse… does (browsePatch), so the patch box browses that project (d-23).  The session keeps the folder a pane
// opened (libraryPaneKey), so the page opens as it was left.  Each of the page's panes is one of these, made by index.
#include "PluginLibrary.h"
#include "PluginProcessor.h"
#include "UiLibraryColumn.h"
#include <functional>
#include <future>
#include <memory>
#include <vector>

// [d-21] Two panes: a copy needs two, and the page has room for two projects' columns side by side
inline constexpr int kLibraryPanes = 2;
// The session's property for a pane's folder
juce::Identifier libraryPaneKey(int pane);

class LibraryPane : public juce::Component, private juce::Timer {
public:
    LibraryPane(VSynthEmuProcessor& p, int pane);
    ~LibraryPane() override;
    LibraryPane(const LibraryPane&) = delete;
    LibraryPane& operator=(const LibraryPane&) = delete;

    // `folder`'s project read off the message thread, and the folder kept in the session; refused while one is read
    void open(const juce::File& folder);
    // A test's way in: the read waited for and taken now, as the timer would take it
    void waitForRead();
    // The project listed; none before one is read
    const LibraryProject* project() const { return project_.get(); }
    LibraryColumn& column(XtEditKind kind);
    void clearSelection();
    // What the title line says, and in which colour
    struct Line {
        juce::String text;
        juce::Colour colour;
    };
    Line line() const;
    juce::TextButton& openButton() { return open_; }
    std::function<void(int pane)> onSelect;   // a selection made in this pane, by its index

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void take();
    void choose();
    void selected(XtEditKind kind, const std::vector<int>& numbers);
    void play(int number);
    VSynthEmuProcessor& processor_;
    const int pane_;
    std::unique_ptr<LibraryProject> project_;
    std::future<LibraryProject> reading_;
    juce::File readingFolder_;
    juce::TextButton open_ { "Open..." };
    std::unique_ptr<juce::FileChooser> chooser_;
    std::vector<std::unique_ptr<LibraryColumn>> columns_;
};
