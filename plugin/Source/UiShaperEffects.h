#pragma once
// The SHAPER page's EFFECTS card (v743; research/UI_DESIGN.md {#shaper-page}; the XT's FX tab [FW 0x893b9240]): a row
// each for MFX, Chorus and Reverb, its switch, its Type and the main parameters rom.2 names for that Type, up to
// three.  Each is the FX page's own parameter: the plugin's where it has one, else the processor's by its ID.
#include "PluginProcessor.h"
#include "PluginShaper.h"
#include "UiKnob.h"
#include <array>
#include <memory>
#include <optional>

class ShaperEffectRow : public juce::Component {
public:
    // What a block's row is made from
    struct Block {
        const char* name;
        const char* onParameter;
        const char* typeParameter;
        std::vector<XtShaperEffect> XtShaperLists::*main;            // rom.2's main parameters, by Type
        std::vector<std::string> XtFxCatalog::*types;
        std::vector<std::vector<XtFxParam>> XtFxCatalog::*params;    // every parameter of a Type, their ranges
    };
    ShaperEffectRow(VSynthEmuProcessor& p, const XtShaperLists& lists, const Block& block);
    static constexpr int kKnobs = 3, kHeight = 60;
    // The Type's knobs made again where it changed, and the processor's own values followed
    void refresh();
    Knob* knob(int i) const { return knobs_[static_cast<size_t>(i)].made.get(); }
    void resized() override;

private:
    struct ShaperDial {
        std::unique_ptr<Knob> made;
        std::optional<XtFxParam> own;   // the processor's by its ID; none for a parameter of the plugin's
    };
    ShaperDial knobFor(int id, const juce::String& name) const;
    VSynthEmuProcessor& processor_;
    const XtShaperLists& lists_;
    const Block& block_;
    juce::ToggleButton on_;
    juce::ComboBox type_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAttached_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAttached_;
    std::array<ShaperDial, kKnobs> knobs_;
    std::optional<int> shownType_;
};

class ShaperEffects : public juce::Component {
public:
    ShaperEffects(VSynthEmuProcessor& p, std::shared_ptr<const ShaperLibrary> library);
    static constexpr int kRows = 3, kHeight = kRows * ShaperEffectRow::kHeight;
    ShaperEffectRow& row(int i) { return *rows_[static_cast<size_t>(i)]; }
    void refresh();
    void resized() override;

private:
    std::shared_ptr<const ShaperLibrary> library_;   // held for the rows' lists
    std::array<std::unique_ptr<ShaperEffectRow>, kRows> rows_;
};
