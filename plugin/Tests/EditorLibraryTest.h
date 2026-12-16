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
