// Each block's own colour (UiBlockColours.h; v658)
#include "UiBlockColours.h"
#include "UiBlockKinds.h"
#include "UiLook.h"
#include <array>

namespace Blocks {

namespace {

// Palette A (the user's choice, 2026-12-04, from the mock-up's three): a colour a block, as Blocks::kPath orders them,
// each 3:1 or more on a panel and none the modulation's, the ROM's ready or the warning colour
constexpr std::array<juce::uint32, kCount> kPalette {
    0xFFF5A524,   // the first OSC: amber, D's accent
    0xFFFF6B8A,   // the second OSC: rose
    0xFFB9A3FF,   // MOD: lavender
    0xFF5B8CFF,   // the first COSM: blue
    0xFFA8D34B,   // the second COSM: lime
    0xFFC9CCD2,   // AMP: silver
};

}

// By the block's kind and index alone, so a mode's own tables (the VC-2's) share the V-Synth's colours (v661)
std::optional<juce::Colour> colourOf(const Block& b) {
    const int at = indexOf(b.kind, b.index);
    if (at < 0) return std::nullopt;
    return juce::Colour(kPalette[(size_t)at]);
}

void tint(juce::Component& c, const Block& b) {
    if (const auto colour = colourOf(b)) c.setColour(Look::blockColourId, *colour);
}

void fade(juce::Component& c, const Block& b) {
    c.setAlpha(unheardWhy(b).isEmpty() ? 1.0f : kFaint);
}

}
