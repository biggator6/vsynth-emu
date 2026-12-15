#pragma once
// VSynthEmuProjectTest's parts (ProjectTest.cpp, v600 on): a project's own files through the processor.
#include "TestChecks.h"
#include "../Source/PluginProcessor.h"
#include "../Source/XtFiles.h"
#include <juce_core/juce_core.h>
#include <optional>

// A patch saved (ProjectSaveTest.cpp, v602): every patch of the image's, applied and saved unchanged, is its file byte
// for byte; one value of each kind moved (a tone's knob, COSM 2's typed cutoff, an effect's knob, the MFX type's own
// parameter, the name) lands in the saved file and moves no other part of it; Save As's next slot and the name it takes
void projectSaveChecks(VSynthEmuProcessor& p, const juce::File& rom, const juce::File& work, TestChecks& check);
// A project saved (ProjectSaveAsTest.cpp, v603), `p` holding `patch`, a patch of a project of one link: saved
// unchanged, its files byte for byte; a folder there already refused; an outside plain WAV in at the next slot, named
// for the XT to import, the saved patch on it; a patch from no project alone at slot 001
void projectSaveAsChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& rom,
                         const juce::File& work, TestChecks& check);
// A project saved with a wave from outside on OSC 2 (ProjectSavePlayedTest.cpp, v703, d-29 and d-30): a plain WAV the
// plugin plays encoded saved as the XT's file of that type, a stereo float WAV converted to one the XT's loader takes
// (its samples the plugin's import of the float's), each saved project's patch playing in a fresh processor as the
// plugin plays the patch with the outside file, the report naming what was written and converted; a V-Synth wave
// played as its file copied as it is, and with its loop moved written with that loop; two outside waves at two slots;
// saved again unchanged no second file, its loop moved a new one; a link from outside copied as it is, its loop moved too
void projectSavePlayedChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& rom,
                             const juce::File& work, TestChecks& check);
// OSC `osc`'s Wave Number in zone 1 of a saved patch's file, -1 if it isn't a patch (ProjectSaveAsTest.cpp)
int savedWave(const juce::File& patch, int osc);
// How many files a folder holds, the hidden ones passed over (ProjectSaveWavesTest.cpp)
int fileCount(const juce::File& folder);
// A patch saved in its project with a wave changed (ProjectSaveWavesTest.cpp, v677), `patch` a patch of a project
// whose OSC 1 plays a wave of it: on a copy of the project, a wave from outside put on the OSC and the patch saved
// over is in the copy's Wave folder at the next slot, the patch's Wave Number on it; saved again, no second copy;
// loaded again, the patch plays it; saved as another patch from there, the wave's own slot; in a folder that is no
// project's the Wave Number is the loaded patch's and nothing is copied; the project's first wave put back saves its
// own slot; v703: a plain file in the project's own Wave folder keeps its slot and plays loaded again
void projectSaveWavesChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& work,
                            TestChecks& check);
// The patch as the processor would save it now, read back by the firmware's reader (ProjectSaveTest.cpp)
std::optional<XtPatchFile> savedNow(const VSynthEmuProcessor& p, const juce::String& name);
// The PATCH Init (ProjectInitTest.cpp, v473): on a processor holding an image patch of several zones and a project's
// patch browsed, and on a fresh one: the firmware's initialized patch (xtFwPatchInit, which xt_files holds to the
// window's own EXECUTE): its name, its zones, zone 1's controls and its arpeggio as its store gives them, the store kept,
// and saved unchanged the init's store byte for byte, so every parameter is the firmware's; no wave, the patch browsed
// as it was
void projectInitChecks(const juce::File& rom, const juce::File& work, TestChecks& check);
// The factory banks (FactoryBankTest.cpp, v659): a ROM opened in each mode writes its bank into the app folder, the
// image's Internal.prj or Internal.vc2 byte for byte, its patches, links and settings counted, no part left beside it;
// a bank there written over by nothing (a patch changed and one taken away stay so), one taken away whole written again;
// the ROM... choice's first (playFactoryFirst) in each mode: 001 played and browsed in a new instance, nothing once a
// patch is loaded, nothing with a patch loaded by hand or one browsed
void factoryBankChecks(const juce::File& rom, TestChecks& check);
