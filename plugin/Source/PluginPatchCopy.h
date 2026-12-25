#pragma once
// PATCH Copy and RHYTHM Copy on what plays (v736; HARDWARE_FIRMWARE.md {#patch-copy}): one part of the patch playing, or
// of a patch of the project browsed, onto a zone of the patch playing; in a Rhythm Kit, of a key onto a key.  rom.2's own
// copy (XtFwPatchCopy.h) makes the store, and what it changed goes onto the parameters, the panel first taken to the
// zone or the key copied to, every note kept; an OSC's wave goes with it, with its edits where it is one playing.  The
// copy is the session's until a save, as on the XT.
// Two of the XT's own faults aren't copied (d-67): from the kit playing, RHYTHM Copy reads the source key's zone out of
// the patch of the key it goes to, and it takes a key over all fifteen splits for zone 1's.  Message thread.
#include "PluginProject.h"
#include "XtFwPatchCopy.h"
#include <optional>
#include <string>

class VSynthEmuProcessor;

struct PluginCopyAsk {
    XtCopyPart part = XtCopyPart::zone;
    std::optional<int> stored;   // of the project: a patch's place among its patches, in a kit a kit's number; none:
                                 // TEMP, what plays
    int fromAt = 0, toAt = 0;    // zones, 0 to 15; in a kit keys, C2 to C7
    int fromUnit = 0, toUnit = 0;   // of an OSC's or a COSM's copy, which of the two
};

struct PluginPatchCopy {
    // False, `why` saying why: with no firmware, while a wave is being encoded (a part of a zone's), for a part that is
    // the whole patch's from TEMP, or for a patch that isn't there or can't be read
    static bool run(VSynthEmuProcessor& p, const ProjectPatches& project, const PluginCopyAsk& ask,
                    std::string* why = nullptr);
    // Why the XT has no such copy, empty where it has: the effects, the arpeggio and the steps are the patch's own, so
    // they come from a stored one alone
    static juce::String whyNot(const PluginCopyAsk& ask);
};
