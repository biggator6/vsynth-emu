#pragma once
// A VC-2 patch saved (v802; HARDWARE_FIRMWARE.md {#vc2-patch-save}): the loaded patch's store with every move of the
// VC-2's parameters and of the effect types' own in it (PluginVc2Play::current; rom.4's defaults with no patch), named,
// and the .p02 written by rom.4's own routines (Vc2PatchSave.h).  So a patch saved unchanged is its file byte for byte.
// The system's parameters aren't a patch's and aren't in it.  Message thread.
#include <juce_core/juce_core.h>
#include <cstdint>
#include <string>
#include <vector>

class VSynthEmuProcessor;

// The patch as a .p02's bytes under `name` (its first 12 characters); false (and why) without rom.4 or by its writer
bool vc2PatchFileOf(VSynthEmuProcessor& p, const juce::String& name, std::vector<uint8_t>& file,
                    std::string* why = nullptr);
// And written to `file`, the patch playing then named so too, as the XT's is once written; nothing renamed on a failure
bool saveVc2Patch(VSynthEmuProcessor& p, const juce::String& name, const juce::File& file, std::string* why = nullptr);
