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
    XtEditState opened;                     // the files as the folder holds them (v612: what a double-click plays)
};

// `folder`'s project as the XT's load holds it, its rows read: refused (and why) with no ROM, for a folder holding no
// Patch or Wave folder, and for a project the XT's load refuses (XtProjectEdit::open)
LibraryProject libraryOpen(const juce::File& folder);
// The rows, the partners and the waves' size read again from the edit model, after an edit (v612)
void libraryRefresh(LibraryProject& project);
// A column's rows, and how many hold a file
const std::vector<LibraryRow>& libraryRows(const LibraryProject& project, XtEditKind kind);
int libraryFilled(const LibraryProject& project, XtEditKind kind);
// The other column's numbers a selection of `kind`'s numbers lights: a patch's waves, a wave's players
std::set<int> libraryPartners(const LibraryProject& project, XtEditKind kind, const std::vector<int>& numbers);
// The file a patch's number holds in the project's folder, none for an empty number; and none (and why) for a patch
// the folder doesn't hold as the edits left it: its file, or a wave it plays, edited since the folder was read (v612)
std::optional<juce::File> libraryPatchFile(const LibraryProject& project, int number, std::string* why = nullptr);

// The page's edits (v612; PluginLibraryEdits.cpp), each the model's, the rows read again after it.  A drop (d-22):
// files of a column of `from` dropped at a number of `into`, over it or before it, in a pane (`from` is `into`) moved
// and with Option copied, between panes copied and with Option moved (brought, a patch with its waves, then removed
// from `from`); several at the next numbers in order (XtProjectEdit::putMany, bringMany)
struct LibraryDrop {
    XtEditKind kind = XtEditKind::patch;
    std::vector<int> numbers;
    int to = 0;
    XtEditPlace place = XtEditPlace::over;
    bool option = false;
};
bool libraryDrop(LibraryProject& into, LibraryProject& from, const LibraryDrop& drop, std::string* why);
// The numbers a drop over its number would put a file over: those holding a file, but the dropped files themselves
std::vector<int> libraryOverwrites(const LibraryProject& into, const LibraryProject& from, const LibraryDrop& drop);
// Delete: the files at `numbers` gone (XtProjectEdit::removeMany)
bool libraryRemove(LibraryProject& project, XtEditKind kind, const std::vector<int>& numbers, std::string* why);
// Rename: XtProjectEdit::rename
bool libraryRename(LibraryProject& project, XtEditKind kind, int number, const std::string& name, std::string* why);
// Undo: the last edit taken back, false when there is none
bool libraryUndo(LibraryProject& project);
