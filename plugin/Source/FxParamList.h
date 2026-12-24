#pragma once
// A list of effect parameters by the firmware's ID, each its name and a slider, scrolling where it's longer than its
// place: the V-Synth's FX page's (FxPanel, whose own it was until v801) and the VC-2's (Vc2FxPage).  A slider holds the
// firmware's raw number and sends that: its text is all that's the XT's own.
#include "UiParts.h"
#include "XtFxControl.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// A page's controls styled in its palette
void styleFxLabel(juce::Label& l, const Ui::Palette& c);
void styleFxSlider(juce::Slider& s, int textBoxW, const Ui::Palette& c);

class FxParamList final : public juce::Viewport {
public:
    // Where the values are, and how one reads: message thread
    struct Source {
        std::function<int(int id, int fallback)> get;
        std::function<void(int id, int value)> set;
        std::function<std::string(const XtFxParam& p, int value)> text;
    };
    // `columns`: at most; a list that fits down the first stays in it
    FxParamList(const Ui::Palette& palette, Source source, int columns = 1);
    ~FxParamList() override;

    void show(const std::vector<XtFxParam>& params);
    void follow();   // the values as the source has them, but for one being dragged or typed
    void resized() override;

private:
    struct Row {
        juce::Label name;
        juce::Slider value;
        int id = -1, def = 0;
    };
    void give(Row& row, const XtFxParam& p);
    void lay();
    const Ui::Palette colours_;
    const Source source_;
    const int columns_;
    juce::Component grid_;
    std::vector<std::unique_ptr<Row>> rows_;
    int shown_ = 0;
};
