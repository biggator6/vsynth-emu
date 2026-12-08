#pragma once
// A slider's value typed (v686; research/UI_DESIGN.md, "The pages"): a double-click on the slider opens a text field
// over it holding its value's text, selected.  Return sets the number typed; Escape, or a click away, leaves the value
// as it was.  For a slider whose text is its value's number (a zone's Range Upper): text that is no number, or a number
// outside the slider's range, is refused, never clamped, the field kept open with its text in the warning colour.
// v688: a slider whose text is its value's in another form (Start Offset's time) gives its own reading of a text, and
// a knob, whose dial is narrow, the field's place.
#include "UiMidiLearn.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <optional>

class TypedValue {
public:
    // A text's value, none for text that gives none
    using Parse = std::function<std::optional<double>(const juce::String&)>;
    // Where the field goes in the owner; none: over the slider
    using Place = std::function<juce::Rectangle<int>()>;
    // The field made a hidden child of `owner`, which holds `slider`; the slider's double-click opens it.  The text
    // read by `parse`, `number` if none
    TypedValue(juce::Component& owner, LearnSlider& slider, Parse parse = {}, Place place = {});
    juce::TextEditor& field() { return field_; }   // the checks'
    void open();
    // Digits, with a sign or a point, and nothing else; none for any other text
    static std::optional<double> number(const juce::String& text);

private:
    LearnSlider& slider_;
    Parse parse_;
    Place place_;
    juce::TextEditor field_;
    void commit();
    void close();
};
