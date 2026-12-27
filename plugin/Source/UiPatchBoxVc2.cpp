// The patch box's part that is the VC-2's alone: the PATCH PALETTE's window (v814) and what follows its menu's patch
// management (v804); from UiPatchBox.cpp as they stood (v815).
#include "UiPatchBox.h"

void PatchBox::openPalette(juce::Component& at) {
    const juce::Component::SafePointer<PatchBox> box(this);
    const auto loadOne = [box](const juce::File& patch) { return box != nullptr && box->load(patch); };
    palette_ = Vc2PaletteCard::open(processor_, at, loadOne);
}

void PatchBox::managed() {
    saves_ = -1;   // the project listed again
    refresh();
}
