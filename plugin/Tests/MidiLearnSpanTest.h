#pragma once
#include "TestChecks.h"
#include <juce_core/juce_core.h>

// A controller learnt on an OSC's Start Offset spans the wave it plays (MidiLearnSpanTest.cpp, v699), among
// VSynthEmuMidiTest's checks: `osc` the OSC, `work` the run's own folder for its test wave
void learntStartSpan(TestChecks& check, const juce::File& rom, const juce::File& work, int osc);
