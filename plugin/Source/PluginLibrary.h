#pragma once
// A project as the LIBRARY page lists it (v611; research/UI_DESIGN.md {#library-page}, research/LIBRARIAN_PLAN.md step
// 5): the librarian's edit model of a project's folder (XtProjectEdit, which later versions edit) and, read from it,
// what each number's row shows: its name, whether it holds a file, and a wave's marks, the V-Synth Librarian's (its
// manual, 3-1): played by some patch, or a link to a preset wave.  And a selection's partners in the other column: a
// patch's the waves it plays, a wave's the patches that play it.  Opened off the message thread: 512 patches'
// references are read by the firmware (about 1.4 s).  Needs xtFwOpen.  Not for the audio thread.
#include "XtProjectEdit.h"
#include <juce_core/juce_core.h>
#include <array>
#include <optional>
#include <set>
#include <string>
#include <vector>

// One number's row: its number, its name (a patch's own, a wave's record), whether it holds a file, and a wave's marks
struct LibraryRow {
    int number = 0;
    std::string name;
    bool filled = false, played = false, link = false;
};

struct LibraryProject {
    juce::File folder;
    std::optional<XtProjectEdit> edit;      // none when the project couldn't be opened, and `why`
    std::string why;
    bool readOnly = false;                  // the factory project (d-25): saved with Save As alone
    // Each column's rows, by number less one, in kXtEditColumns' order; and each patch's waves, by number less one
    std::array<std::vector<LibraryRow>, kXtEditColumns.size()> rows;
    std::vector<std::set<int>> wavesOf;
    uintmax_t waveBytes = 0;                // the project's waves' size, as the Librarian shows it
};

// `folder`'s project as the XT's load holds it, its rows read: refused (and why) with no ROM, for a folder holding no
// Patch or Wave folder, and for a project the XT's load refuses (XtProjectEdit::open)
LibraryProject libraryOpen(const juce::File& folder);
// A column's rows, and how many hold a file
const std::vector<LibraryRow>& libraryRows(const LibraryProject& project, XtEditKind kind);
int libraryFilled(const LibraryProject& project, XtEditKind kind);
// The other column's numbers a selection of `kind`'s numbers lights: a patch's waves, a wave's players
std::set<int> libraryPartners(const LibraryProject& project, XtEditKind kind, const std::vector<int>& numbers);
// The file a patch's number holds in the project's folder, none for an empty number
std::optional<juce::File> libraryPatchFile(const LibraryProject& project, int number);
