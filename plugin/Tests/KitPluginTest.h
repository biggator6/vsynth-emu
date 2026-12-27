#pragma once
#include <juce_core/juce_core.h>

// A Rhythm Kit through the processor (KitPluginTest.cpp, v732), run by VSynthEmuArpPluginTest last, or alone as its mode
// `kit`: 0 if every check holds, its summary the last line
int kitPluginTest(const juce::File& rom, const juce::File& work);
// Its keys edited (KitKeysTest.cpp, v733), run after it, or alone as the mode `kitkeys`
int kitKeysTest(const juce::File& rom, const juce::File& work);
// Its tools, its saves among them (KitToolsTest.cpp, v735), run after them, or alone as the mode `kittools`
int kitToolsTest(const juce::File& rom, const juce::File& work);
// PATCH Copy and RHYTHM Copy (PatchCopyTest.cpp, v736), run after them, or alone as the mode `patchcopy`
int patchCopyTest(const juce::File& rom, const juce::File& work);
// The waves of the zones the panel left, in a session (ZoneSessionTest.cpp, v737), or alone as the mode `zonesession`
int zoneSessionTest(const juce::File& rom, const juce::File& work);
// A patch's Category (CategoryTest.cpp, v738), or alone as the mode `category`
int categoryTest(const juce::File& rom, const juce::File& work);
// Compare (CompareTest.cpp, v739), or alone as the mode `compare`
int compareTest(const juce::File& rom, const juce::File& work);
// Randomize (RandomTest.cpp, v740), or alone as the mode `random`
int randomTest(const juce::File& rom, const juce::File& work);
