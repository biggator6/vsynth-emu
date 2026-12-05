#pragma once
#include "TestChecks.h"
#include <juce_core/juce_core.h>

// The V-Synth's controls read from the parameters (ControlsReadTest.cpp, v664), among VSynthEmuMidiTest's checks
void controlsRead(TestChecks& check, const juce::File& rom);
