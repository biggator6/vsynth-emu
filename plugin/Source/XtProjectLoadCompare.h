#pragma once
// What the XT holds after a project's load by rom.2 (XtFwLoad.h) against the model's read of the same files (v608's
// comparison, out of XtProjectLoadCheck.cpp in v609 for its second user, XtProjectEditCheck.cpp; XT_FILES_MAIN):
//   - each patch file, by its number: its name, the name the load gives the patch (xtLoadedName) as the save
//     names it (xtSavedFileName), and its bytes, the model's store with that name set (xtPatchNameSets) as rom.2's
//     writer writes it, on one machine (xtFwPatchRewrite, v609; v608 set and wrote on two);
//   - each wave file, by its number: the model's wave there (xtProjectWaveAt), its record's name as the save names it.
// A number one of them holds and the other doesn't is counted apart; the first few of each difference printed.
#ifdef XT_FILES_MAIN
#include "XtFwLoad.h"
#include "XtProjectCheck.h"

struct XtLoadCompare : XtCheckTally {
    int patchNames = 0, patchBytes = 0, patchAlone = 0, waveNames = 0, waveAlone = 0;
    int wrong() const { return patchNames + patchBytes + patchAlone + waveNames + waveAlone + failed; }
};
// `loaded`, the load of `source`, against `project`, the model's read of it
XtLoadCompare xtCompareLoad(const XtProjectSource& source, const XtProject& project, const XtFwLoaded& loaded);
#endif
