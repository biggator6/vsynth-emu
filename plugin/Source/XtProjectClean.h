#pragma once
// A project cleaned as the XT's DISK Clean Project cleans it (v606; research/LIBRARIAN_PLAN.md step 3;
// HARDWARE_FIRMWARE.md {#clean-project}): the plan of what stays and where, made by rom.2's own clean (XtFwClean.h).
// Each wave a patch plays, and with the option every user wave, kept at a number closed up from 1, the rest deleted;
// each patch's waves renumbered; without the other option the patches closed up from 1, but Rhythm mode's 493 … 512.
// After it the XT empties the project's folder and saves what it holds (v607, {#clean-files}): the plan's files are
// those, each named as rom.2's save names it; a wave's and a .s00's bytes are its file's, a patch's its store after
// the clean, which rom.2's writer (xtFwPatchFile) writes.  Putting them in a folder is the librarian's save (step 4).
// No JUCE.  Needs xtFwOpen.  Not for the audio thread.
#include "XtFwClean.h"
#include "XtProject.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// A wave kept: its number before and after, its file and the file it becomes (a user wave a .wav, a link a .w00)
struct XtCleanWave {
    int from = 0, to = 0;
    std::string file, newFile;
};
// A patch kept: its number before and after, its file and the file it becomes, and its store after the clean
struct XtCleanPatch {
    int from = 0, to = 0;
    std::string file, newFile;
    std::vector<uint8_t> store;
};
struct XtCleanPlan {
    std::vector<XtCleanWave> waves;      // by the number they come from
    std::vector<int> deleted;            // the waves the clean deletes, in its order
    std::vector<XtCleanPatch> patches;   // by their new number
    // The .s00 files kept as they are: of the three the save writes (xtFwSystemNames), in its order, those the project
    // has (one it hasn't the XT writes from what it holds, which the plan can't)
    std::vector<std::string> system;
};

// What a project's load leaves in the wave store, by number 0 … 999: a link where the first file at a number is a
// .w00, a user wave where it is any other the model reads (an XT .wav, a .vpw, a plain .wav or .aif: the project
// load's four loaders, HARDWARE_FIRMWARE.md {#lib-xt}; d-24 is step 4's), none where there's none
std::vector<XtCleanHeld> xtCleanHeld(const XtProject& project);
// An empty number's store, as the bank holds it before a project's load: the firmware's default patch (the one a file is
// read over) with its state 2; none (and why) if the firmware fails.  xtCleanBank's, and the load's (v608)
std::optional<std::vector<uint8_t>> xtEmptyBankStore(std::string* why);
// The bank a project's load leaves: each number's store from its first file, an empty number xtEmptyBankStore's.  None
// (and why) for a patch file that isn't one.
std::optional<std::vector<std::vector<uint8_t>>> xtCleanBank(const XtProjectSource& source, const XtProject& project,
                                                             std::string* why = nullptr);

// The plan of rom.2's clean `cleaned` of `project`: each wave its table numbers, each patch the bank holds after, where
// the renumbering's copies brought it from
XtCleanPlan xtCleanPlanOf(const XtProject& project, const XtFwCleaned& cleaned);
// The project's clean with `options`: none (and why) for a patch file that isn't one, or a clean that fails
std::optional<XtCleanPlan> xtProjectClean(const XtProjectSource& source, const XtProject& project,
                                          const XtCleanOptions& options, std::string* why = nullptr);

#ifdef XT_FILES_MAIN
class XtDiskImage;
// xt_files' cleans (XtProjectCleanCheck.cpp): the image's Internal.prj and each project beside the ROM with each of
// the four settings; prints a line each, gives how many came out wrong
int xtProjectCleanCheck(const std::string& rom, const XtDiskImage& disk);
// And their files (XtProjectCleanFilesCheck.cpp, v607): the plan's against what rom.2's save writes after the clean
int xtProjectCleanFilesCheck(const std::string& rom, const XtDiskImage& disk);
#endif
