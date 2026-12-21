#pragma once
// Each block's own colour (research/UI_DESIGN.md, "The look"; v658, the user's palette A, 2026-12-04): a block on a
// mode's path draws in its colour where D drew the accent, its rack panel (its knobs, switches, display and border
// when selected), its chip on the path and its views in the lower panel.  One colour a block, in the path's order, the
// same in both modes: the VC-2's blocks (v453's own tables) since v661, the user's "Yes, do v659", 2026-12-04.
#include "UiBlocks.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

namespace Blocks {

std::optional<juce::Colour> colourOf(const Block& b);   // none: a kind and index not on the path

// The block's colour given to a component, for it and what it holds to draw in (Look::blockColour); with none, nothing
void tint(juce::Component& c, const Block& b);

// v715: a block nothing of which is heard (unheardWhy, UiBlockKinds.h; the VC-2's COSM 2) drawn faint, as d-6's
// parameters are (research/UI_DESIGN_VC2.md, d-31): a component of it given that alpha, any other whole
inline constexpr float kFaint = 0.4f;
void fade(juce::Component& c, const Block& b);

}
