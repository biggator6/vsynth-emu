#pragma once
#include <juce_core/juce_core.h>

// A Rhythm Kit through the processor (KitPluginTest.cpp, v732), run by VSynthEmuArpPluginTest last, or alone as its mode
// `kit`: 0 if every check holds, its summary the last line
int kitPluginTest(const juce::File& rom, const juce::File& work);
