#pragma once
// The XT's factory banks (v659, the user's request of 2026-12-04: "the plugin should load the factory patches (both
// v-synth and vc2) when the ROM is initially loaded"; HARDWARE_FIRMWARE.md {#factory-banks}).  The update's disk image
// holds them as the XT's internal drive does once the update has written the image onto it: Internal.prj (512 patches,
// 224 links to preset waves) and Internal.vc2 (128 patches, 58 links), each with its three .s00 files.  The plugin does
// the same: when a ROM opens, the mode's project is written from the image into the plugin's own folder
// (factoryProject, PluginProject.h), once, and from then on it is a project like any other, browsed, loaded and saved
// into.  And a patch browsed, by mode: loaded and marked in the session, as the patch box's are and the ROM... choice's
// first.  Message thread.
#include "PluginMode.h"
#include <juce_core/juce_core.h>
#include <string>

class VSynthEmuProcessor;

// The mode's factory project written into the plugin's folder from the disk image PluginPresetWaves finds beside the
// firmware: each file read through the image's FAT, into a folder of its own, moved into place whole.  Nothing is
// written when the project is there, so the patches saved into it stay; one taken away whole comes back.  True if
// it's there after; false, and why, with no image, one without the mode's project, or a file unwritten.
bool writeFactoryBank(PluginMode mode, std::string* why = nullptr);
// A patch of the processor's mode loaded and, if it loads, marked in the session as the patch browsed
bool browsePatch(VSynthEmuProcessor& p, const juce::File& patch);
// The editor's choice of the ROM (the user's "List and play 001", 2026-12-04): with no patch loaded and none browsed,
// the factory project's first patch browsed, as the XT plays after a Factory Reset; true if it played
bool playFactoryFirst(VSynthEmuProcessor& p);
