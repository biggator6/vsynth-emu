#pragma once
// D's header (research/UI_DESIGN.md, "The window"; UI step 1): the wordmark and the build under it, the mode's name
// (V-SYNTH or VC-2: the processor's, the build's; v453 to v498 a switch of the session's mode, d-15, gone in v499), the
// patch box (UiPatchBox.h, its own from v601: the patch's name, what it misses, its project to browse, Browse…), the
// tempo played (v712: the host's on HOST), the Effects switch, the ROM's state and the ROM… button.  In VC-2 mode the
// patch box is a .p02's and loads one, the tempo the VC-2's Patch Tempo, and a MIC chip beside the patch box says
// whether the vocoder is heard, and why not (research/UI_DESIGN_VC2.md, "6. The mic's state"); on its other
// side PALETTE opens the patches kept at hand (v814, UiVc2Palette.h).
#include "PluginMode.h"
#include "PluginProcessor.h"
#include "UiPatchBox.h"
#include <functional>
#include <memory>

class Header : public juce::Component {
public:
    explicit Header(VSynthEmuProcessor& p);   // in the processor's mode, for its life
    std::function<void()> onMic;              // the MIC chip pressed: the VOCODER page
    PluginMode mode() const { return mode_; }
    // The patch's name and what it misses, the tempo, the mic and the ROM's state, as they are now (the editor's timer)
    void refresh();
    juce::TextButton& paletteButton() { return paletteOpen_; }   // v814: the VC-2's PATCH PALETTE
    // ROM...'s file chosen: the image opened and, with no patch loaded, the factory bank's first played (v659,
    // PluginFactoryBank.h; a test's way in)
    void romChosen(const juce::File& file);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    VSynthEmuProcessor& processor_;
    const PluginMode mode_;
    juce::Label build_, tempo_, romState_;
    PatchBox patch_;
    juce::TextButton rom_ { "ROM..." };
    juce::TextButton mic_ { "MIC" };
    juce::TextButton paletteOpen_ { "PALETTE" };
    juce::ToggleButton effects_ { "Effects" };
    juce::AudioProcessorValueTreeState::ButtonAttachment effectsAtt_;
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::Rectangle<int> patchBox_, tempoBox_;
    void chooseRom();
};
