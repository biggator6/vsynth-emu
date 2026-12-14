#pragma once
// Patches of one project brought into another as the XT's Import Files brings them (v605; research/LIBRARIAN_PLAN.md
// step 2 and d-17; HARDWARE_FIRMWARE.md {#import-files}): the plan of what goes where, made by rom.2's own routines
// (XtFwImport.h) as its task 0x8948e330 runs them.  Each wave the patches play at a new number, each patch at a free
// number with its waves renumbered and its file written by rom.2's writer.  The plan is files and numbers; putting
// them in a folder is the librarian's save (step 4).  No JUCE.  Needs xtFwOpen.  Not for the audio thread.
#include "XtProject.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// A wave the patches play: its number where it comes from, its new number, and its file and the file it becomes.  A
// number with no file has none: the XT's import gives it its number and loads nothing (0x89497430's -0x3c, which the
// task passes over), so the patches point at an empty number.
struct XtImportWave {
    int from = 0, to = 0;
    std::string file, newFile;
};
// A patch brought in: its number where it comes from, its new number, its new file's name and bytes
struct XtImportPatch {
    int from = 0, to = 0;
    std::string newFile;
    std::vector<uint8_t> bytes;
};
// What the import does: too few free patch numbers, or wave numbers, bring nothing in (the task's -0x22, -0x21)
enum class XtImportRoom { fits, noPatchNumbers, noWaveNumbers };
struct XtImportPlan {
    XtImportRoom room = XtImportRoom::fits;
    std::vector<XtImportWave> waves;      // by the number they come from
    std::vector<XtImportPatch> patches;   // in the order asked
    int passedOver = 0;                   // patches whose store says an empty slot, which the task brings none of
};

// Project `from`'s patches at `slots` (the first file at each number, in that order) brought into project `to`: none
// (and why) for a number with no patch, a file that isn't one or a routine that fails
std::optional<XtImportPlan> xtProjectImport(const XtProjectSource& fromSource, const XtProject& from,
                                            const std::vector<int>& slots, const XtProject& to,
                                            std::string* why = nullptr);

#ifdef XT_FILES_MAIN
class XtDiskImage;
// xt_files' imports (XtProjectImportCheck.cpp): the image's Internal.prj and each project beside the ROM brought into
// a new project, into each other and into a project of 999 waves; prints a line each, gives how many came out wrong
int xtProjectImportCheck(const std::string& rom, const XtDiskImage& disk);
#endif
