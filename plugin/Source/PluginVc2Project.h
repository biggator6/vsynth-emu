#pragma once
// A VC-2 project saved (v803; HARDWARE_FIRMWARE.md {#vc2-project-save}), saveProject's for the VC-2: a new folder,
// NAME.vc2, of the browsed patch's project's patches, wave links and .s00 system files as they are, the patch playing
// saved over its own slot.  A patch from no project goes with the patches beside it, or alone at slot 001 with none
// browsed, and takes the factory project's links and system files, which the XT needs beside it.  The .s00 files are
// the source project's, without the plugin's system parameters.  Message thread.
#include "PluginProjectSave.h"

// As saveProject.  False (and why) too without rom.4, or without the disk image where the factory's files are needed
bool saveVc2Project(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& dest, ProjectSaved& report,
                    std::string* why = nullptr);
