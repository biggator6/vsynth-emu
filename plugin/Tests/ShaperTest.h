#pragma once
// VSynthEmuShaperTest's parts (v743; HARDWARE_FIRMWARE.md {#sound-shaper}): the templates and their load,
// ShaperTest.cpp; the SHAPER page, ShaperPageTest.cpp.
#include "TestChecks.h"
#include "TestControls.h"
#include "../Source/PluginShaper.h"

// A template by its group's and its own name; none, and said, if it isn't there
ShaperPlace shaperPlaceOf(const ShaperLibrary& library, const juce::String& group, const juce::String& name,
                          TestChecks& check);
// Every group's templates, in their order
std::vector<ShaperTemplate> everyTemplate(const ShaperLibrary& library);
// The page before the update is there, then with it: its rows, its pads, its effects; pictures into `shots` where named
void shaperPageWithout(VSynthEmuProcessor& p, TestChecks& check);
void shaperPageChecks(VSynthEmuProcessor& p, TestChecks& check, const juce::File& shots);
// A finger on the pad as a host hears it, the steps through the templates, a knob named by its OSC's wave, and Rhythm
// mode's refusal (ShaperPlayTest.cpp)
class ShaperPage;
struct ShaperTestPage {
    VSynthEmuProcessor& p;
    TestChecks& check;
    ShaperPage& page;
    const ShaperLibrary& library;

    void choose(ShaperPlace at) const;   // as a click chooses it: its group, then itself
    juce::String knobParameter(int knob) const;
};
void shaperPlayChecks(const ShaperTestPage& t);
