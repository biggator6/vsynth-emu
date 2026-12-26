#pragma once
// A project's patches, to browse (v601; research/UI_DESIGN.md, "The patch box"): the XT keeps a project as a folder
// (NAME.prj, a VC-2's NAME.vc2) holding Patch, its patches each named by its slot ("002 HouseOfWax.p00"), and Wave
// beside it.  A patch's project is its Patch folder's parent; a patch in a folder of any other name is browsed with
// that folder's.  By file name, so by slot; a patch kind by its extension, a V-Synth's p00 or a VC-2's p02.  No firmware.
#include "PluginMode.h"
#include <juce_core/juce_core.h>
#include <cstdint>
#include <optional>
#include <vector>

// A mode's patches as the XT keeps them (v659; the first two were UiPatchBox.cpp's): their files' extension, the
// session's key for the patch browsed, and the project the XT's internal drive holds from the factory, its bank
struct ModePatches {
    const char* extension;
    const char* browsedKey;
    const char* factoryProject;
};
const ModePatches& modePatches(PluginMode mode);
// The mode's factory project where the plugin keeps it, in its own folder (appDir; PluginFactoryBank.h writes it)
juce::File factoryProject(PluginMode mode);

struct ProjectPatches {
    juce::File project;               // the project's folder, or the patches' own
    juce::Array<juce::File> patches;  // its patches, by file name
    std::optional<int> at;            // the patch asked about, among them
};

// The project `patch` is in, and its patches of `extension`, `at` the patch's place
ProjectPatches projectOf(const juce::File& patch, const juce::String& extension);
// A project's folder (one holding Patch, or holding the patches themselves) and its patches of `extension`
ProjectPatches projectAt(const juce::File& folder, const juce::String& extension);
// The project of the patch a session says was browsed, by its path; with none, the mode's factory project
// (the patch box's, v659; its own function from v742, the MSM's Copy Graph taking it too)
ProjectPatches browsedProject(PluginMode mode, const juce::String& patch);
// The project's name to show: its folder's, as the XT lists it
juce::String projectName(const ProjectPatches& p);

// A file's slot, its name's first three digits before a space ("002 HouseOfWax" gives 2); none for a file without one
// (v602, moved here from UiPatchSave.cpp in v603 for a project's save)
std::optional<int> slotOfFile(const juce::File& file);
// A project folder's next free slot ("NNN name.ext", one past the highest any file there holds), the file Save As…
// offers and a project's save gives an outside wave
juce::File nextSlotFile(const juce::File& folder, const juce::String& name, const juce::String& extension);
// A patch's or a wave's name from its file's ("002 HouseOfWax" gives "HouseOfWax"; a name with no slot is its own)
juce::String patchNameOfFile(const juce::File& file);
// A file's bytes, none if it won't read (v703: a wave a project's save gives the XT, and its check's)
std::optional<std::vector<uint8_t>> fileBytesOf(const juce::File& file);
