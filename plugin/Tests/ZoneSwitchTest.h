#pragma once
#include <juce_core/juce_core.h>

// The processor's zone switch, a patch's load and save on its Current Zone, and the session (ZoneSwitchTest.cpp, v683),
// run by VSynthEmuArpPluginTest after XtSynth's panel, or alone as its mode `zoneswitch`: 0 if every check holds, its
// summary the last line
int zoneSwitchTest(const juce::File& rom, const juce::File& work);
