#pragma once
// A slider's value typed (v686; research/UI_DESIGN.md, "The pages"): a double-click on the slider opens a text field
// over it holding its value's text, selected.  Return sets the number typed; Escape, or a click away, leaves the value
// as it was.  For a slider whose text is its value's number (a zone's Range Upper): text that is no number, or a number
// outside the slider's range, is refused, never clamped, the field kept open with its text in the warning colour.
#include "UiMidiLearn.h"
#include <juce_gui_basics/juce_gui_basics.h>

class TypedValue {
public:
    // The field made a hidden child of `owner`, which holds `slider`; the slider's double-click opens it
    TypedValue(juce::Component& owner, LearnSlider& slider);
    juce::TextEditor& field() { return field_; }   // the checks'
    void open();

private:
    LearnSlider& slider_;
    juce::TextEditor field_;
    void commit();
    void close();
};
