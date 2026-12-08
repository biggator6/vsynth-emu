#pragma once
#include <juce_core/juce_core.h>

// A zone's own wave in a project's save (ZoneProjectTest.cpp, v685), run by VSynthEmuArpPluginTest after the zone
// switch: 0 if every check holds, its summary the last line
int zoneProjectTest(const juce::File& rom, const juce::File& work);
