// A slider's value typed (UiTypedValue.h, v686)
#include "UiTypedValue.h"
#include "UiLook.h"
#include <optional>
#include <utility>

namespace {
constexpr float kFontSize = 11.0f;
} // namespace

std::optional<double> TypedValue::number(const juce::String& text) {
    const juce::String t = text.trim();
    if (!t.containsOnly("+-.0123456789") || !t.containsAnyOf("0123456789")) return std::nullopt;
    return t.getDoubleValue();
}

TypedValue::TypedValue(juce::Component& owner, LearnSlider& slider, Parse parse, Place place)
    : slider_(slider), parse_(parse ? std::move(parse) : Parse(&TypedValue::number)), place_(std::move(place)) {
    field_.setComponentID("typedValue");
    field_.setFont(Look::mono(kFontSize));
    field_.setJustification(juce::Justification::centred);
    field_.setColour(juce::TextEditor::backgroundColourId, Look::field);
    field_.setColour(juce::TextEditor::outlineColourId, Look::accent);
    field_.setColour(juce::TextEditor::focusedOutlineColourId, Look::accent);
    field_.onReturnKey = [this] { commit(); };
    field_.onEscapeKey = [this] { close(); };
    field_.onFocusLost = [this] { close(); };
    owner.addChildComponent(field_);
    slider_.onDoubleClick = [this] { open(); };
}

// Over the slider, its value's text selected, ready for a number
void TypedValue::open() {
    field_.setBounds(place_ ? place_() : slider_.getBounds());
    field_.setColour(juce::TextEditor::textColourId, Look::text);
    field_.setText(slider_.getTextFromValue(slider_.getValue()), juce::dontSendNotification);
    field_.applyColourToAllText(Look::text);
    field_.setVisible(true);
    if (field_.isShowing()) field_.grabKeyboardFocus();
    field_.selectAll();
}

// The number typed to the slider, as a drag to it would set it; refused, the field kept, if it is no number in range
void TypedValue::commit() {
    const std::optional<double> number = parse_(field_.getText());
    const juce::Range<double> range = slider_.getRange();
    if (!number || *number < range.getStart() || *number > range.getEnd()) {
        field_.setColour(juce::TextEditor::textColourId, Look::warning);
        field_.applyColourToAllText(Look::warning);
        return;
    }
    slider_.setValue(*number, juce::sendNotificationSync);
    close();
}

void TypedValue::close() {
    field_.setVisible(false);
}
