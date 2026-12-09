#pragma once
#include <juce_core/juce_core.h>

// The Multi Step Modulator's plugin side (MsmPluginTest.cpp, v193), run by VSynthEmuArpPluginTest after the arpeggio's
// checks: 0 if every check holds, its summary the last line
int msmPluginTest(const juce::File& rom, const juce::File& work);
// v691 (MsmCcPluginTest.cpp): the MSM's tracks to MIDI CC, through MIDI learn; the same, after msmPluginTest
int msmCcPluginTest(const juce::File& rom, const juce::File& work);

class VSynthEmuProcessor;
// The analog saw at once, the MSM on or off with Key Sync `keySync`, track 1 at quarters stepping 0 and +63 by turns
// (msmHeard's, v193; shared by MsmCcPluginTest.cpp, v691)
void msmSawSetUp(VSynthEmuProcessor& p, bool on, float keySync);
