#pragma once
// A knob made from a parameter's ID: the dial on the parameter, its name under it and the parameter's own text of its
// value under that (research/UI_DESIGN.md, "The look"; UI step 1).  Its width is its owner's; its height is heightFor.
// v688: or a knob in the same look whose owner gives its dial a range and keeps it on a parameter (StartKnobs).
#include <juce_audio_processors/juce_audio_processors.h>
#include "UiMidiLearn.h"
#include <memory>

class Knob : public juce::Component {
public:
    Knob(juce::AudioProcessorValueTreeState& state, const juce::String& id, const juce::String& name, int dialSize);
    Knob(const juce::String& name, int dialSize);   // v688: its dial on nothing until its owner binds it

    static int heightFor(int dialSize) { return dialSize + 2 * kTextH + 1; }
    // The modulation's reach as proportions of the range, drawn as a ring; none if lo == hi
    void setModulation(float lo, float hi);
    LearnSlider& dial() { return dial_; }
    void showValue();   // the dial's value's text under it (v688: again, when its owner's text for it changed)
    void resized() override;

private:
    static constexpr int kTextH = 13;
    LearnSlider dial_ { juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox };   // v463: right-click, MIDI learn
    juce::Label name_, value_;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment_;   // none for an owner's (v688)
    int size_;
};
