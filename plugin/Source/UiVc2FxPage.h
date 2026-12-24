#pragma once
// The VC-2 mode's FX page (v453; research/UI_DESIGN_VC2.md, "FX"): the patch's MFX, Chorus and Reverb, each its switch on
// its title, its Type and levels; the System card (Master Level, Output Gain, and v812 Master Tune and Key Shift) and
// the system's output EQ beside it; the PATCH EQ, its two bands' curve drawn over their controls (d-5); and the types'
// own parameters across the bottom (Vc2TypeCard, v801), edits by ID as the V-Synth's (the user's scope, 2026-11-21).
#include "PluginProcessor.h"
#include "UiCard.h"
#include <memory>
#include <vector>

class Vc2TypeCard;

class Vc2FxPage : public juce::Component {
public:
    explicit Vc2FxPage(VSynthEmuProcessor& p);
    ~Vc2FxPage() override;
    void resized() override;
    void visibilityChanged() override;

private:
    std::vector<std::unique_ptr<Card>> left_, right_;
    std::unique_ptr<Vc2TypeCard> types_;
};
