#pragma once
// The VC-2's FX page's card of an effect type's own parameters (v801; research/UI_DESIGN_VC2.md, "FX"): which block's,
// MFX, Chorus or Reverb, on its title; the title the block and its type; the list the V-Synth's (FxParamList), its
// values the patch's store's (PluginVc2Play::fxParam).  It follows the block's Type and the store, as FxPanel does.
#include "FxParamList.h"
#include "PluginProcessor.h"
#include "UiCard.h"

class Vc2TypeCard final : public Card, private juce::Timer {
public:
    explicit Vc2TypeCard(VSynthEmuProcessor& p);
    void showBlock(int block);   // 0 MFX, 1 Chorus, 2 Reverb
    void refresh();              // what its timer does, for the page as it shows and the checks
    void follow(bool on);        // its timer, on while the page shows
    FxParamList& list() { return *list_; }

private:
    void timerCallback() override { refresh(); }
    VSynthEmuProcessor& p_;
    FxParamList* list_ = nullptr;   // the body, the card's own
    int block_ = 0, shownBlock_ = -1, shownType_ = -1;
};
