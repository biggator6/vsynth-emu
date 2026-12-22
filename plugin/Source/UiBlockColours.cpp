// Each block's own colour (UiBlockColours.h; v658)
#include "UiBlockColours.h"
#include "UiBlockKinds.h"
#include "UiLook.h"
#include "UiSkin.h"

namespace Blocks {

static_assert(Skins::kBlocks == (size_t)kCount, "a skin has a colour for each block on the path");

// The skin worn's (v720; UiSkin.cpp's rows, the dark one's the user's palette A, 2026-12-04), as Blocks::kPath orders
// them: by the block's kind and index alone, so a mode's own tables (the VC-2's) share the V-Synth's colours (v661)
std::optional<juce::Colour> colourOf(const Block& b) {
    const int at = indexOf(b.kind, b.index);
    if (at < 0) return std::nullopt;
    return juce::Colour(Skins::worn().blocks[(size_t)at]);
}

void tint(juce::Component& c, const Block& b) {
    if (const auto colour = colourOf(b)) c.setColour(Look::blockColourId, *colour);
}

void fade(juce::Component& c, const Block& b) {
    c.setAlpha(unheardWhy(b).isEmpty() ? 1.0f : kFaint);
}

}
