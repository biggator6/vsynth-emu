#pragma once
// VSynthEmuRomTest's checks of the VC-2's waves at the plugin's start (v504, RomWavesTest.cpp)
#include "TestChecks.h"
#include <juce_core/juce_core.h>
#include <string>

// The waves this process's start loaded from the disk image beside rom.4 (rom.2 at `rom`), against rom.4's own load of
// the same files, and two fresh runs: one ending as the load runs, which must end at once
void wavesAtStart(TestChecks& check, const juce::File& rom);
// v654: two fresh runs, each in an app folder of its own holding rom.4 alone, then given rom.2 or rom.4 from beside
// `rom`, where the disk image is: each should take it
void wavesBesideChosen(TestChecks& check, const juce::File& rom);
// v704, RomWavesShownTest.cpp: what the VC-2's PCM OSC shows of each Wave Number from the waves this process loaded
// (rom.2 at `rom`, the disk image beside it), against the disk image's own files; and its display's words and picture
void wavesShown(TestChecks& check, const juce::File& rom);
// A fresh run's part by its argument (rom.2 at `rom`), what it prints, and what it gives back: -1 when `mode` isn't
// one of these
int wavesChild(const juce::String& mode, const juce::File& rom);
