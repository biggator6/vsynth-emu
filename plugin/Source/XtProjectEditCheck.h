#pragma once
// xt_files' project edits (v609, XT_FILES_MAIN): what XtProjectEditCheck.cpp, the edits, and XtProjectEditSaved.cpp,
// the save and load of what they left, share.
#ifdef XT_FILES_MAIN
#include "XtEditOracle.h"
#include "XtImportTestWaves.h"
#include "XtRng.h"
#include <optional>
#include <string>

class XtDiskImage;

// A file the edits import (v610): a test file, whether rom.2's project load takes it alone in a project (its verdict,
// XtProjectImportWaveCheck.cpp's), and the name the XT's load gives its record back once imported
struct XtImportFile {
    XtImportTestWave wave;
    bool taken = false;
    std::string loaded;
};
// A project the check edits: its name in the lines, its source and the files its edits import
struct XtEditProject {
    std::string name;
    const XtProjectSource& source;
    const std::vector<XtImportFile>& imports;
};
// The project files are brought from, opened, and its oracle: none where there is no other project
struct XtEditOther {
    const XtProjectEdit* edit = nullptr;
    const XtEditOracle* oracle = nullptr;
};
// The image's Internal.prj and the first project beside the ROM, each opened once, each the other's side to bring from
class XtEditSides {
public:
    XtEditSides(const XtProjectSource& image, const XtProjectSource* beside) {
        imageEdit = XtProjectEdit::open(image);
        imageOracle.emplace(image);
        if (!beside) return;
        besideEdit = XtProjectEdit::open(*beside);
        besideOracle.emplace(*beside);
    }
    XtEditOther ofImage() const { return besideEdit ? XtEditOther { &*besideEdit, &*besideOracle } : XtEditOther {}; }
    XtEditOther ofBeside() const { return imageEdit ? XtEditOther { &*imageEdit, &*imageOracle } : XtEditOther {}; }
private:
    std::optional<XtProjectEdit> imageEdit, besideEdit;
    std::optional<XtEditOracle> imageOracle, besideOracle;
};

// One seed's run (out of XtProjectEditCheck.cpp in v610, for the import's edit): the model and its oracle, the project
// files are brought from, the files imported, the draws, the edits one took and the other didn't, how they differ
struct XtEditRun {
    XtProjectEdit& model;
    XtEditOracle& oracle;
    XtEditOther other;
    const std::vector<XtImportFile>& imports;
    Rng rng;
    int unlike = 0;
    XtEditDiff diff;
};
// Where a file goes: a held number half the time (so that a file is put over one, or the files move up), any number
// of the column else; over or before
XtEditDrop xtEditDrawDrop(XtEditRun& r, XtEditKind kind);
// The model took an edit (`took`) as the oracle did (`expected`) or not: one that took it alone has it undone; whether
// both took it
bool xtEditAgree(XtEditRun& r, bool took, bool expected);
// An edit at a drawn drop, by the oracle (`expected`, its edit at the drop) and then the model (`took`), judged by
// xtEditAgree
template <class Expected, class Took>
bool xtEditAtDrop(XtEditRun& r, XtEditKind kind, Expected expected, Took took) {
    const XtEditDrop drop = xtEditDrawDrop(r, kind);
    const bool fromOracle = expected(drop);
    return xtEditAgree(r, took(drop), fromOracle);
}
// Import Wave (v610, XtProjectImportWaveCheck.cpp): a drawn file imported at a drawn number by the model, and by the
// oracle where rom.2's load takes the file
bool xtImportEdit(XtEditRun& r);
// A drawn column, the patches' or the waves'
XtEditKind xtEditDrawColumn(XtEditRun& r);
// The numbers of `kind`'s column `edit` holds a file at, in order
std::vector<int> xtEditHeld(const XtProjectEdit& edit, XtEditKind kind);
// Several files at once (v612, XtProjectEditManyCheck.cpp): two to four held numbers of a drawn column, in order,
// moved, copied, brought from the other project or removed by the model and by the oracle
bool xtManyEdit(XtEditRun& r);
// The many edits' Undo and a refusal partway, on fixed numbers, as the draws seldom reach them (v612): the first,
// second and fourth held patches moved over the number below the fourth, refused by both at the second put, the first
// put's move gone with it; then the first two copied before the first, one edit on both, undone once on each; each
// compared.  How many of the two came out as they should (refused, taken)
int xtManySweep(XtEditRun& r);
// The import files' line (v610): each test file alone in a project as the model names it, loaded by rom.2, against
// the model's import of it; the files and their verdicts, how many came out wrong added to `wrong`
std::vector<XtImportFile> xtImportFiles(const std::string& rom, int& wrong);

// What one sequence of edits left (`model`, the oracle's `oracle`), from `opened`: the rewritten patches' stores
// against their opened ones but for their waves and names (XtEditOracle::bodies); the project saved (Save As) into a
// fresh temporary folder, loaded there by rom.2's own project load against the model's read of the folder
// (xtCompareLoad), opened again the same as the model, saved over itself (Save) the same; and every edit undone, the
// project as opened.  A line; how many came out wrong.
int xtEditSavedCheck(const std::string& line, XtProjectEdit& model, const XtEditOracle& oracle,
                     const XtProjectEdit& opened);
// The whole check: a line each project and seed, and the projects beside the ROM as they were; how many came out wrong
int xtProjectEditCheck(const std::string& rom, const XtDiskImage& disk);
#endif
