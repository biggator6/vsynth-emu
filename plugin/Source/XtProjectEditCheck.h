#pragma once
// xt_files' project edits (v609, XT_FILES_MAIN): what XtProjectEditCheck.cpp, the edits, and XtProjectEditSaved.cpp,
// the save and load of what they left, share.
#ifdef XT_FILES_MAIN
#include "XtEditOracle.h"
#include <optional>
#include <string>

class XtDiskImage;

// A project the check edits: its name in the lines and its source
struct XtEditProject {
    std::string name;
    const XtProjectSource& source;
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
