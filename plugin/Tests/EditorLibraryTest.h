#pragma once
// The LIBRARY page's checks (v611 EditorLibraryTest.cpp, v612 EditorLibraryEditTest.cpp): what they share
#include "EditorTest.h"
#include "../Source/UiLibraryPage.h"

// The page shown, none and said when the instrument hasn't one
LibraryPage* libraryPage(SynthEditor& ed, TestChecks& check);
// `folder`'s project opened in a pane and its read waited for
void openRead(LibraryPane& pane, const juce::File& folder);
// A row pressed at its painted middle through the drawing's own hit test, with `mods`, and double-clicked when `twice`;
// false when the press reaches no row of the column
bool pressRow(SynthEditor& ed, LibraryColumn& column, int number, juce::ModifierKeys mods, bool twice = false);
// The page's edits (v612): drops through a column's own drop target, Delete, Rename, the row's menu, Undo, Select
// All, on copies of the factory project in `work`
void libraryEditChecks(SynthEditor& ed, VSynthEmuProcessor& p, const juce::File& work, TestChecks& check);
// The page's project actions (v613, EditorLibraryFileTest.cpp): the tool line's New, Save, Save As…, Clean…, Import
// Wave…, the unsaved mark, the question before edits are dropped, the patch played followed by a Save, a pane on the
// saved folder reading it again, the edits kept over a new page; on the page's two panes, after the edits' checks
void libraryFileChecks(SynthEditor& ed, VSynthEmuProcessor& p, LibraryPane& a, LibraryPane& b, const juce::File& work,
                       TestChecks& check);

// Exchange by the row's menu (EditorLibraryExchangeTest.cpp, v730), on a copy of the factory project
void libraryExchangeChecks(SynthEditor& ed, LibraryPane& a, TestChecks& check);

// The patches by category (EditorCategoryTest.cpp, v738), on the same
void libraryCategoryChecks(SynthEditor& ed, LibraryPane& a, TestChecks& check);
// The row a number is in, among the numbers the column shows (v738); -1 for one it doesn't
int rowShowing(const LibraryColumn& column, int number);

// What the checks share (v613: out of EditorLibraryEditTest.cpp's own).  A row's name, none for an empty number; the
// names of a run of rows
std::string nameAt(LibraryPane& pane, XtEditKind kind, int number);
std::vector<std::string> namesAt(LibraryPane& pane, XtEditKind kind, int first, int last);
// A copy of the factory project named `name` in `work`, its patches from `emptyFrom` on gone
juce::File projectCopy(const juce::File& work, const juce::String& name, int emptyFrom);
// A key pressed as the window offers it: to `focus`, then each parent until one takes it
bool keyIn(juce::Component& focus, const juce::KeyPress& key);
// `source`'s selection dragged and dropped on `target`'s row `number`, over it or before it, with Option or not, through
// the target's own drop target: whether it took the drag and drew where it would drop
bool dropOn(LibraryColumn& target, LibraryColumn& source, int number, XtEditPlace place, bool option);
// A pane's Undo button, on its tool line (v613)
inline juce::TextButton& undoOf(LibraryPane& pane) {
    return pane.tool(LibraryTool::undo);
}
