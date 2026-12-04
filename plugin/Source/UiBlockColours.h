#pragma once
// Each block's own colour (research/UI_DESIGN.md, "The look"; v658, the user's palette A, 2026-12-04): a block on the
// V-Synth's path draws in its colour where D drew the accent, its rack panel (its knobs, switches, display and border
// when selected), its chip on the path and its views in the lower panel.  One colour a block, in the path's order.  A
// mode's own tables (the VC-2's, v453) have none: its blocks keep the accent.
#include "UiBlocks.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

namespace Blocks {

std::optional<juce::Colour> colourOf(const Block& b);   // none: a mode without block colours

// The block's colour given to a component, for it and what it holds to draw in (Look::blockColour); with none, nothing
void tint(juce::Component& c, const Block& b);

}
