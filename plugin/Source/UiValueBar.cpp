// A number in a bar (UiValueBar.h, v729)
#include "UiValueBar.h"
#include "UiLook.h"
#include "UiTypedValue.h"

std::unique_ptr<LearnSlider> ValueBar::make(const Def& def) {
    auto made = std::make_unique<LearnSlider>(juce::Slider::LinearBar, juce::Slider::NoTextBox);
    made->getProperties().set(Look::editorsOwn, true);
    made->setRange(def.least, def.most, 1.0);
    made->setSkewFactorFromMidPoint(def.middle);
    made->setSliderSnapsToMousePosition(false);
    made->textFromValueFunction = [unit = def.unit](double v) { return juce::String(juce::roundToInt(v)) + unit; };
    made->setValue(def.first, juce::dontSendNotification);
    return made;
}

std::optional<double> ValueBar::number(const juce::String& text) {
    static constexpr const char* kWords = " %/ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    return TypedValue::number(text.trimCharactersAtStart(kWords).trimCharactersAtEnd(kWords));
}
