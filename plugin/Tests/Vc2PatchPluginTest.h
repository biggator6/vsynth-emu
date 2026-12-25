#pragma once
// A VC-2 patch's load and its session (v452): VSynthEmuArpPluginTest's part for them, Vc2PatchPluginTest.cpp.
#include "TestChecks.h"
#include <juce_core/juce_core.h>
#include <vector>

struct DiskPatch;
class VSynthEmuProcessor;

// On rom.2's image, with rom.4 and the disk image beside it; 0 when every check holds
int vc2PatchPluginTest(const juce::File& rom, const juce::File& work);
// v802: a VC-2 patch's save, on the disk image's `patches` (Vc2PatchSaveTest.cpp)
void vc2ProjectSaveChecks(TestChecks& check, const juce::File& rom, const juce::File& work);   // v803
void vc2ManageChecks(TestChecks& check, const juce::File& rom, const juce::File& work);        // v804
// v807 and v809: what a project's system files keep, each on a VC-2 session just opened
void vc2MicsChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work);
void vc2ChordsChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work);
void vc2PaletteChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work);   // v814
void vc2WavesChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work);   // v810: the wave library
void vc2CosmTypeChecks(TestChecks& check, const std::vector<DiskPatch>& patches, const juce::File& work);
void vc2PatchSaveChecks(TestChecks& check, const std::vector<DiskPatch>& patches, const juce::File& work);
