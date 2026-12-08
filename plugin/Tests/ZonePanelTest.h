#pragma once
#include <juce_core/juce_core.h>

// XtSynth's panel (ZonePanelTest.cpp, v682), run by VSynthEmuArpPluginTest after the zones' plugin side: 0 if every check
// holds, its summary the last line
int zonePanelTest(const juce::File& rom, const juce::File& work);
