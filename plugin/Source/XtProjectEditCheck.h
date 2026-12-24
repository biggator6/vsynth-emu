#pragma once
// xt_files' project edits (v609, XT_FILES_MAIN): what XtProjectEditCheck.cpp, the edits, and XtProjectEditSaved.cpp,
// the save and load of what they left, share.
#ifdef XT_FILES_MAIN
#include "XtEditOracle.h"
#include "XtFwLoad.h"
#include "XtImportTestWaves.h"
#include "XtRng.h"
#include <filesystem>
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

// The model's file ids against the oracle's identities over a run (v613): each pair seen at a number, each way, and the
// greatest id seen; how many numbers held a pair unlike one seen before (a move given a new id, a copy given its file's),
// or a new identity an id not newer than every id seen and given by the model (one taken from another project)
struct XtEditIds {
    std::map<int, int> idOfIdentity, identityOfId;
    int greatest = 0;
    int unlike = 0;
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
    XtEditIds ids;
};
// The model and the oracle compared now (XtEditOracle::compare into the run's diff), and their ids and identities at
// every number held into the run's pairs (v613, XtProjectEditIdsCheck.cpp)
void xtEditCompare(XtEditRun& r);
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
// compared.  How many of the two came out as they should (refused, taken); none where fewer than four patches are held
// (v613: a new project's run)
std::optional<int> xtManySweep(XtEditRun& r);
// Exchange (v730): in each column two held numbers drawn, and a held number with an empty one each way round, and the
// numbers it refuses (one twice, two empty, one past the column), each by the model and by the oracle and compared;
// what they took is left in, for the save and the undo after it.  How many were taken and how many refused, in words
std::string xtExchangeSweep(XtEditRun& r);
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
// How many files two projects' sources list and the other doesn't, or hold otherwise, folder by folder (v613: out of
// the saved check, for the clean edit's); and `model` saved as a new project in `folder`, then loaded by rom.2: the
// load, none (and why) if it fails
int xtEditListingsUnlike(const XtProjectSource& a, const XtProjectSource& b);
std::optional<XtFwLoaded> xtEditSavedAndLoaded(const XtProjectEdit& model, const std::filesystem::path& folder,
                                               std::string* why);
// The whole check: a line each project and seed, and the projects beside the ROM as they were; how many came out wrong
int xtProjectEditCheck(const std::string& rom, const XtDiskImage& disk);
// Clean Project as one edit (v613, XtProjectEditCleanCheck.cpp): each project as it is keeping both of the clean's
// options, and with every fifth patch out keeping neither, cleaned by the model against rom.2's clean and its save
// after it, each kept file's identity, saved and loaded by rom.2, undone; a line each, how many came out wrong
int xtProjectEditCleanCheck(const std::string& rom, const XtDiskImage& disk);
#endif
