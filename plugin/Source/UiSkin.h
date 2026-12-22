#pragma once
// The skins (v720; research/UI_DESIGN.md, "The skins"): each a whole palette of D's, one row of kSkins (UiSkin.cpp); the
// one worn is the process's, so every editor open in a host shows the same, and it is kept for every project in the
// plugin's settings (PluginAppFolder.h).  Look's names (UiLook.h: Look::ground ...) are Tones, each read from the skin
// worn at the moment it is used, so what paints with one needs nothing told; what was given a colour as it was made (a
// label's text) is made again (SynthEditor::wear).
#include <juce_graphics/juce_graphics.h>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace Skins {

using Argb = std::uint32_t;
inline constexpr size_t kBlocks = 6;   // the path's blocks, as Blocks::kPath orders them (UiBlockColours.cpp holds it)

struct Skin {
    const char* id;     // the setting's value: never changed once released
    const char* name;   // the View menu's
    bool light;         // dark text on a light ground: JUCE's own parts take its light scheme
    // UI_DESIGN.md's tokens, in its table's order
    Argb ground, header, panel, raised, lower, field, edge, divider, track, text, label, muted, dim, accent, mod, ready,
        warning;
    Argb onLit;                      // text and marks on a part filled with the accent or a block's colour
    Argb onChosen;                   // a joined button's text when it is chosen (Ui::Segmented)
    Argb whiteKey, blackKey;         // the footer's keyboard
    float zoneLift;                  // how much lighter each lighter step of the zones' colours is (Footer::zoneColour)
    std::array<Argb, kBlocks> blocks;
};

std::span<const Skin> all();   // the first is D as it was drawn before there were skins, and the one worn with none kept
const Skin& worn();
void wear(const Skin& skin);
const Skin& kept();             // the one kept, or the first with none kept or one this version doesn't know
void keep(const Skin& skin);

// A colour by its name in whichever skin is worn: used wherever a juce::Colour is, its shades as a Colour's own
struct Tone {
    Argb Skin::*of;
    juce::Colour now() const { return juce::Colour(worn().*of); }
    operator juce::Colour() const { return now(); }
    juce::Colour withAlpha(float alpha) const { return now().withAlpha(alpha); }
    juce::Colour withMultipliedAlpha(float by) const { return now().withMultipliedAlpha(by); }
    juce::Colour interpolatedWith(juce::Colour other, float share) const {
        return now().interpolatedWith(other, share);
    }
};

}
