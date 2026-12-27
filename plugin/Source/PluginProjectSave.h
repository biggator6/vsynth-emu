#pragma once
// A project saved (v603; HARDWARE_FIRMWARE.md, "A project saved"): a new project folder (NAME.prj) holding the browsed
// project's patches, waves (its links among them) and .s00 system files as they are, the current patch saved over its
// own slot (PluginPatchSave.h); and each PCM OSC's wave from outside the project in at the next free Wave slot, the
// saved patch's Wave Number on it.  v703 (the user's d-29 and d-30, 2026-12-15; v603's report, that the XT must import
// a plain file itself, withdrawn: rom.2's project load imports one as its Import Files does, v610): a V-Synth wave the
// OSC plays as its file holds it, or a link, goes as it is; any other is the XT's own file of what the plugin plays,
// written on the encode pool after the save by rom.2's routines as Save Wave… writes one (PluginProjectWaves.h), from
// the file, or from the audio the plugin plays where the XT's loader refuses the file.  With no project browsed, the
// project is the current patch at slot 001 and its waves.  Message thread.
#include "PluginMode.h"
#include <juce_core/juce_core.h>
#include <string>

class VSynthEmuProcessor;

struct ProjectSaved {
    juce::File patch;               // the current patch's file in the new project
    int patches = 0, waves = 0;     // the files the new project holds
    // v703: the waves the XT writes after the save (d-30), by their files' names in the new project, and of them those
    // whose files its loader refuses, written from the audio the plugin plays (d-29)
    juce::StringArray written, converted;
    int outside = 0;   // v814: the VC-2 palette's entries whose patches the project hasn't, empty in it
};

// A new project's folder begun, either mode's (v803): made, and `own`'s .s00 files, its Wave folder and the mode's patches
// of `ownPatches` copied in as they are, counted in `report`; no `own`, the folder alone.  False (and why) for a folder
// that's there or can't be made, or a file that won't copy
bool startProject(const juce::File& own, const juce::File& ownPatches, const juce::File& dest, PluginMode mode,
                  ProjectSaved& report, std::string* why);

// `patch` the browsed patch's file (none for a patch not from one); `dest` the new project's folder, which mustn't be
// there yet.  False (and why) for a folder that's there, a file that can't be copied or written, a wave from outside
// still encoding, or a failed save; the waves to write go to the encode pool, which the status line says the end of
bool saveProject(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& dest, ProjectSaved& report,
                 std::string* why = nullptr);

// A patch saved over its file or as another (v677; the patch box's Save and Save As…): in a project's Patch folder,
// each PCM OSC's wave goes with it as a project's save takes one (a wave from outside copied into the project's Wave
// folder at the next free slot, or left at the slot the folder holds it at already; a wave of the folder at its own),
// the saved patch's Wave Number on it, so the patch loaded again plays the wave it was saved with.  In a folder of any
// other name it is savePatch's: no wave copied, each Wave Number the loaded patch's.  False (and why) as savePatch's,
// or a wave that won't copy.  v703: a wave from outside taken as saveProject takes one
bool savePatchInProject(VSynthEmuProcessor& p, const juce::String& name, const juce::File& file,
                        std::string* why = nullptr);

// The Rhythm Kit playing saved as kit `kit` of the project whose patches are in `patches` (v735; [FW 0x893d0db0], the
// XT's Write, which writes its five patches to a kit's five numbers): each over the number's file, or as a file of its
// own, "NNN name.p00", where the number has none; a file whose patch had another name takes the new one's.  Their waves
// go as savePatchInProject's do.  The kit playing is then kit `kit`, as on the XT, its first patch's file the one
// browsed.  All five are made before the first is written.  False (and why) as above, or with no kit playing.
// saveProject writes a playing kit's five into the new project the same way
bool saveKit(VSynthEmuProcessor& p, const juce::File& patches, int kit, std::string* why = nullptr);
