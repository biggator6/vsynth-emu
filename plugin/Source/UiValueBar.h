#pragma once
// A number in a bar, dragged, or typed over it (TypedValue): the WAVE page's rows' (v729, out of UiSampleEditRow.cpp,
// v727), each the editor's own and no parameter
#include "UiMidiLearn.h"
#include <memory>
#include <optional>

namespace ValueBar {
struct Def {
    double least, most, first;
    const char* unit;   // said after the number
    double middle;      // the value the bar's middle is at, so a drag reaches a length worth having
};
std::unique_ptr<LearnSlider> make(const Def& def);
// A number typed, its unit after it or not
std::optional<double> number(const juce::String& text);
} // namespace ValueBar
