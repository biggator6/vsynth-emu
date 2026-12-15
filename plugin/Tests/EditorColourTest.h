#pragma once
// The blocks' colours' checks that hold in either mode's editor (EditorColourTest.cpp; v658, both modes v661), and what
// the panels' drawings take from them (EditorColourPanelsTest.cpp)
#include "EditorTest.h"
#include <optional>
#include <vector>

namespace BlockColour {

// What holds a block's controls: its rack panel (first, where it has one), its lower views and its envelopes' tiles
std::vector<juce::Component*> holdersOf(SynthEditor& ed, int block);
// Drawn in its block's colour with none of the accent left
void drawnOwn(juce::Component& c, juce::Colour own, const juce::String& what, TestChecks& check);
// Its pixels in its block's colour (v704: for what a drawing adds)
int ownPixels(juce::Component& c, juce::Colour own);
// The block a kind's drawing is checked on: its first whose colour isn't the accent, so a part left in the accent shows
// (the first OSC's colour is the accent); none if no block of the kind has another
std::optional<int> drawnBlockOf(Blocks::Kind kind);
// On the editor's SYNTH page: every block holds its colour and the Time Trip column its OSCs'; an OSC's lower panel,
// tiles, chip and Time Trip button drawn in its colour
void blockChecks(SynthEditor& ed, TestChecks& check);

}
