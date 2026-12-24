#pragma once
// An effects' list (FxParamList.h) as it shows: its rows, and each held to what it should be, its name and its range, with
// neither cut short, past the list or over another.  VSynthEmuEditorTest's, the VC-2's effect types' (v801) and its mic
// setting's (v807).
#include "LayoutCheck.h"
#include "TestChecks.h"
#include "../Source/FxParamList.h"
#include <string>
#include <vector>

// The rows as they show: the names, and the sliders beside them
struct FxRows {
    std::vector<juce::Label*> names;
    std::vector<juce::Slider*> values;
};
inline FxRows fxRowsIn(FxParamList& list) {
    FxRows s;
    for (juce::Component* c : list.getViewedComponent()->getChildren()) {
        if (!c->isVisible()) continue;
        if (auto* l = dynamic_cast<juce::Label*>(c)) s.names.push_back(l);
        if (auto* v = dynamic_cast<juce::Slider*>(c)) s.values.push_back(v);
    }
    return s;
}

inline void fxRowsAre(FxParamList& list, const std::vector<XtFxParam>& want, TestChecks& check, const std::string& at) {
    const FxRows s = fxRowsIn(list);
    check(s.names.size() == want.size() && s.values.size() == want.size(),
          at + "shows " + std::to_string(s.values.size()) + " rows for " + std::to_string(want.size()) + " IDs");
    if (s.names.size() != want.size() || s.values.size() != want.size()) return;
    const auto place = list.getViewedComponent()->getLocalBounds();
    for (size_t i = 0; i < want.size(); ++i) {
        const std::string row = at + want[i].name + ": ";
        const juce::Slider& v = *s.values[i];
        check(s.names[i]->getText().toStdString() == want[i].name, row + "the row's name isn't its own");
        check(v.getMinimum() == want[i].low && v.getMaximum() == want[i].high, row + "the range isn't rom.4's");
        check(place.contains(s.names[i]->getBounds()) && place.contains(v.getBounds()), row + "past the list");
        check(!LayoutCheck::textCut(s.names[i]), row + "the name is cut short");
        check(!LayoutCheck::textCut(s.values[i]), row + "the value is cut short");
        for (size_t j = i + 1; j < want.size(); ++j)
            check(!v.getBounds().intersects(s.values[j]->getBounds()), row + "over another row");
    }
}
